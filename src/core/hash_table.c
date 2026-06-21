#include "hash_table.h"
#include <stdlib.h>

/* No da lista encadeada de um bucket. */
typedef struct HNode {
    int           id;
    Task*         task;
    struct HNode* next;
} HNode;

struct HashTable {
    HNode** buckets;
    int     num_buckets;
    int     size;
    long    collisions; /* metrica acumulada */
};

/* Hash de inteiro (Knuth multiplicative). Mantemos simples e
 * deterministico para o comportamento ser reproduzivel no relatorio. */
static unsigned long hash_int(int id, int num_buckets) {
    unsigned long x = (unsigned long)id;
    x = x * 2654435761UL;            /* constante de Knuth */
    return x % (unsigned long)num_buckets;
}

HashTable* hash_table_create(int num_buckets) {
    if (num_buckets < 1) {
        num_buckets = 1;
    }
    HashTable* ht = (HashTable*)malloc(sizeof(HashTable));
    if (ht == NULL) {
        return NULL;
    }
    ht->buckets = (HNode**)calloc((size_t)num_buckets, sizeof(HNode*));
    if (ht->buckets == NULL) {
        free(ht);
        return NULL;
    }
    ht->num_buckets = num_buckets;
    ht->size = 0;
    ht->collisions = 0;
    return ht;
}

void hash_table_destroy(HashTable* ht) {
    if (ht == NULL) {
        return;
    }
    for (int i = 0; i < ht->num_buckets; i++) {
        HNode* n = ht->buckets[i];
        while (n != NULL) {
            HNode* prox = n->next;
            free(n);      /* libera so o no, nunca a Task */
            n = prox;
        }
    }
    free(ht->buckets);
    free(ht);
}

void hash_table_put(HashTable* ht, int id, Task* t) {
    if (ht == NULL) {
        return;
    }
    unsigned long b = hash_int(id, ht->num_buckets);
    /* Se o id ja existe, apenas atualiza o ponteiro. */
    for (HNode* n = ht->buckets[b]; n != NULL; n = n->next) {
        if (n->id == id) {
            n->task = t;
            return;
        }
    }
    /* Insercao nova: se o bucket nao estava vazio, contamos colisao. */
    if (ht->buckets[b] != NULL) {
        ht->collisions++;
    }
    HNode* novo = (HNode*)malloc(sizeof(HNode));
    if (novo == NULL) {
        return;
    }
    novo->id = id;
    novo->task = t;
    novo->next = ht->buckets[b];
    ht->buckets[b] = novo;
    ht->size++;
}

Task* hash_table_get(const HashTable* ht, int id) {
    if (ht == NULL) {
        return NULL;
    }
    unsigned long b = hash_int(id, ht->num_buckets);
    for (HNode* n = ht->buckets[b]; n != NULL; n = n->next) {
        if (n->id == id) {
            return n->task;
        }
    }
    return NULL;
}

int hash_table_remove(HashTable* ht, int id) {
    if (ht == NULL) {
        return 0;
    }
    unsigned long b = hash_int(id, ht->num_buckets);
    HNode* anterior = NULL;
    for (HNode* n = ht->buckets[b]; n != NULL; n = n->next) {
        if (n->id == id) {
            if (anterior == NULL) {
                ht->buckets[b] = n->next;
            } else {
                anterior->next = n->next;
            }
            free(n);
            ht->size--;
            return 1;
        }
        anterior = n;
    }
    return 0;
}

int hash_table_size(const HashTable* ht) {
    return ht ? ht->size : 0;
}

long hash_table_collisions(const HashTable* ht) {
    return ht ? ht->collisions : 0;
}
