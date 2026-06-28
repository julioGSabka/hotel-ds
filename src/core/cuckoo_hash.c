#include "cuckoo_hash.h"
#include <stdlib.h>

/* Slot de uma das duas tabelas. occupied distingue vazio de ocupado
 * (id 0 e uma chave valida, entao nao da para usar id como sentinela). */
typedef struct {
    int   id;
    Task* task;
    int   occupied;
} Slot;

struct CuckooHash {
    Slot* t1;
    Slot* t2;
    int   capacity;   /* tamanho de CADA tabela */
    int   size;       /* total de chaves armazenadas */
    long  rehashes;   /* contagem de reconstrois de tabela */
    long  kicks;      /* expulsoes (deslocamentos) durante insercao */
};

/* Duas funcoes de hash distintas, uma por tabela. */
static int h1(int id, int cap) {
    unsigned long x = (unsigned long)id * 2654435761UL; /* Knuth */
    return (int)(x % (unsigned long)cap);
}
static int h2(int id, int cap) {
    unsigned long x = (unsigned long)id * 40503UL + 17UL; /* outra mistura */
    x ^= x >> 13;
    return (int)(x % (unsigned long)cap);
}

CuckooHash* cuckoo_create(int capacity) {
    if (capacity < 4) {
        capacity = 4;
    }
    CuckooHash* c = (CuckooHash*)malloc(sizeof(CuckooHash));
    if (c == NULL) {
        return NULL;
    }
    c->t1 = (Slot*)calloc((size_t)capacity, sizeof(Slot));
    c->t2 = (Slot*)calloc((size_t)capacity, sizeof(Slot));
    if (c->t1 == NULL || c->t2 == NULL) {
        free(c->t1);
        free(c->t2);
        free(c);
        return NULL;
    }
    c->capacity = capacity;
    c->size     = 0;
    c->rehashes = 0;
    c->kicks    = 0;
    return c;
}

void cuckoo_destroy(CuckooHash* c) {
    if (c == NULL) {
        return;
    }
    free(c->t1);
    free(c->t2);
    free(c); /* nunca libera as Tasks */
}

/* Insercao "crua" (sem rehash) com limite de expulsoes.
 *
 *  Mecanismo de expulsao (cuckoo = cuco, o passaro que expulsa ovos):
 *
 *    tabela 1          tabela 2
 *   +---------+       +---------+
 *   | h1(id)  | <--+  | h2(id)  |
 *   +---------+    |  +---------+
 *        |         |       |
 *    se ocupado,   |   se ocupado,
 *    expulsa e  ---+   expulsa e volta a t1
 *    tenta t2
 *
 *  Se apos 'limite' passos ainda nao acomodou, declaramos ciclo.
 *  A chave que ficou "orfa" (carregada no momento do estouro) e
 *  devolvida via orf_id/orf_t; o chamador a passa ao rehash para
 *  nao perde-la. */
static int insere_cru(CuckooHash* c, int id, Task* t,
                      int* orf_id, Task** orf_t) {
    int limite = 8 * c->capacity + 16; /* limite generoso antes de declarar ciclo */
    int usar_t1 = 1;
    for (int passo = 0; passo < limite; passo++) {
        if (usar_t1) {
            int p = h1(id, c->capacity);
            if (!c->t1[p].occupied) {
                c->t1[p].id = id; c->t1[p].task = t; c->t1[p].occupied = 1;
                return 1;
            }
            /* expulsa o ocupante — conta como colisao */
            c->kicks++;
            int       eid = c->t1[p].id;
            Task*     et  = c->t1[p].task;
            c->t1[p].id = id; c->t1[p].task = t;
            id = eid; t = et;
            usar_t1 = 0; /* o expulso tenta a outra tabela */
        } else {
            int p = h2(id, c->capacity);
            if (!c->t2[p].occupied) {
                c->t2[p].id = id; c->t2[p].task = t; c->t2[p].occupied = 1;
                return 1;
            }
            c->kicks++;
            int   eid = c->t2[p].id;
            Task* et  = c->t2[p].task;
            c->t2[p].id = id; c->t2[p].task = t;
            id = eid; t = et;
            usar_t1 = 1;
        }
    }
    /* Estourou: a chave que sobrou nas maos (id,t) e a orfa. */
    if (orf_id) *orf_id = id;
    if (orf_t)  *orf_t  = t;
    return 0;
}

/* Reconstroi as duas tabelas (eventualmente maiores) reinserindo todas
 * as chaves existentes mais a chave (nid,nt) que nao coube. */
static int rehash(CuckooHash* c, int nid, Task* nt) {
    int old_cap = c->capacity;
    Slot* old1 = c->t1;
    Slot* old2 = c->t2;

    int new_cap = old_cap * 2;
    Slot* new1 = (Slot*)calloc((size_t)new_cap, sizeof(Slot));
    Slot* new2 = (Slot*)calloc((size_t)new_cap, sizeof(Slot));
    if (new1 == NULL || new2 == NULL) {
        free(new1);
        free(new2);
        return 0;
    }
    c->t1 = new1;
    c->t2 = new2;
    c->capacity = new_cap;
    c->size = 0;
    c->rehashes++;

    /* Reinsere todas as antigas. Se alguma reinsercao falhar, repetimos
     * o rehash recursivamente (raro, mas garante progresso) com a chave
     * orfa devolvida por insere_cru. */
    int   orf_id;
    Task* orf_t;
    for (int i = 0; i < old_cap; i++) {
        if (old1[i].occupied) {
            if (!insere_cru(c, old1[i].id, old1[i].task, &orf_id, &orf_t)) {
                free(old1); free(old2);
                return rehash(c, orf_id, orf_t);
            }
            c->size++;
        }
        if (old2[i].occupied) {
            if (!insere_cru(c, old2[i].id, old2[i].task, &orf_id, &orf_t)) {
                free(old1); free(old2);
                return rehash(c, orf_id, orf_t);
            }
            c->size++;
        }
    }
    free(old1);
    free(old2);

    /* Por fim a chave nova. */
    if (!insere_cru(c, nid, nt, &orf_id, &orf_t)) {
        return rehash(c, orf_id, orf_t);
    }
    c->size++;
    return 1;
}

int cuckoo_put(CuckooHash* c, int id, Task* t) {
    if (c == NULL) {
        return 0;
    }
    /* Atualizacao se a chave ja existe. */
    int p1 = h1(id, c->capacity);
    if (c->t1[p1].occupied && c->t1[p1].id == id) {
        c->t1[p1].task = t;
        return 1;
    }
    int p2 = h2(id, c->capacity);
    if (c->t2[p2].occupied && c->t2[p2].id == id) {
        c->t2[p2].task = t;
        return 1;
    }
    /* Insercao nova. */
    int   orf_id;
    Task* orf_t;
    if (insere_cru(c, id, t, &orf_id, &orf_t)) {
        c->size++;
        return 1;
    }
    /* Nao coube: insere_cru deslocou chaves e devolveu a orfa em
     * (orf_id, orf_t). O rehash reinsere tudo que esta nas tabelas +
     * essa orfa, de forma consistente. */
    return rehash(c, orf_id, orf_t);
}

Task* cuckoo_get(const CuckooHash* c, int id) {
    if (c == NULL) {
        return NULL;
    }
    int p1 = h1(id, c->capacity);
    if (c->t1[p1].occupied && c->t1[p1].id == id) {
        return c->t1[p1].task;
    }
    int p2 = h2(id, c->capacity);
    if (c->t2[p2].occupied && c->t2[p2].id == id) {
        return c->t2[p2].task;
    }
    return NULL;
}

int cuckoo_remove(CuckooHash* c, int id) {
    if (c == NULL) {
        return 0;
    }
    int p1 = h1(id, c->capacity);
    if (c->t1[p1].occupied && c->t1[p1].id == id) {
        c->t1[p1].occupied = 0;
        c->size--;
        return 1;
    }
    int p2 = h2(id, c->capacity);
    if (c->t2[p2].occupied && c->t2[p2].id == id) {
        c->t2[p2].occupied = 0;
        c->size--;
        return 1;
    }
    return 0;
}

int cuckoo_size(const CuckooHash* c) {
    return c ? c->size : 0;
}

long cuckoo_rehashes(const CuckooHash* c) {
    return c ? c->rehashes : 0;
}

long cuckoo_kicks(const CuckooHash* c) {
    return c ? c->kicks : 0;
}
