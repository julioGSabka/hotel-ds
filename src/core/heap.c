#include "heap.h"
#include <stdlib.h>

struct Heap {
    Task** data;     /* vetor de ponteiros (nao possui as Tasks) */
    int    size;
    int    capacity;
};

/* Retorna 1 se a tarefa 'a' tem MAIS prioridade que 'b' segundo o
 * criterio do sistema (maior priority; em empate, menor created_at).
 * Centralizar a regra aqui evita divergencia entre heap e baseline. */
static int mais_urgente(const Task* a, const Task* b) {
    if (a->priority != b->priority) {
        return a->priority > b->priority;
    }
    return a->created_at < b->created_at;
}

Heap* heap_create(int capacity) {
    if (capacity < 1) {
        capacity = 1;
    }
    Heap* h = (Heap*)malloc(sizeof(Heap));
    if (h == NULL) {
        return NULL;
    }
    h->data = (Task**)malloc(sizeof(Task*) * (size_t)capacity);
    if (h->data == NULL) {
        free(h);
        return NULL;
    }
    h->size = 0;
    h->capacity = capacity;
    return h;
}

void heap_destroy(Heap* h) {
    if (h == NULL) {
        return;
    }
    free(h->data); /* nao libera as Tasks - nao somos donos delas */
    free(h);
}

static void troca(Task** a, Task** b) {
    Task* tmp = *a;
    *a = *b;
    *b = tmp;
}

/* Dobra a capacidade quando o vetor enche. */
static int garante_espaco(Heap* h) {
    if (h->size < h->capacity) {
        return 1;
    }
    int nova = h->capacity * 2;
    Task** novo = (Task**)realloc(h->data, sizeof(Task*) * (size_t)nova);
    if (novo == NULL) {
        return 0;
    }
    h->data = novo;
    h->capacity = nova;
    return 1;
}

/* Sobe o elemento no indice i ate restaurar a propriedade de heap. */
static void sobe(Heap* h, int i) {
    while (i > 0) {
        int pai = (i - 1) / 2;
        if (mais_urgente(h->data[i], h->data[pai])) {
            troca(&h->data[i], &h->data[pai]);
            i = pai;
        } else {
            break;
        }
    }
}

/* Desce o elemento no indice i ate restaurar a propriedade de heap. */
static void desce(Heap* h, int i) {
    for (;;) {
        int esq = 2 * i + 1;
        int dir = 2 * i + 2;
        int maior = i;
        if (esq < h->size && mais_urgente(h->data[esq], h->data[maior])) {
            maior = esq;
        }
        if (dir < h->size && mais_urgente(h->data[dir], h->data[maior])) {
            maior = dir;
        }
        if (maior == i) {
            break;
        }
        troca(&h->data[i], &h->data[maior]);
        i = maior;
    }
}

void heap_push(Heap* h, Task* t) {
    if (h == NULL || t == NULL) {
        return;
    }
    if (!garante_espaco(h)) {
        return;
    }
    h->data[h->size] = t;
    sobe(h, h->size);
    h->size++;
}

Task* heap_pop(Heap* h) {
    if (h == NULL || h->size == 0) {
        return NULL;
    }
    Task* topo = h->data[0];
    h->size--;
    if (h->size > 0) {
        h->data[0] = h->data[h->size];
        desce(h, 0);
    }
    return topo;
}

Task* heap_peek(const Heap* h) {
    if (h == NULL || h->size == 0) {
        return NULL;
    }
    return h->data[0];
}

int heap_size(const Heap* h) {
    return h ? h->size : 0;
}

int heap_is_empty(const Heap* h) {
    return (h == NULL || h->size == 0) ? 1 : 0;
}

int heap_naive_find_max_index(Task** arr, int n) {
    if (arr == NULL || n <= 0) {
        return -1;
    }
    int melhor = 0;
    for (int i = 1; i < n; i++) {
        if (mais_urgente(arr[i], arr[melhor])) {
            melhor = i;
        }
    }
    return melhor;
}
