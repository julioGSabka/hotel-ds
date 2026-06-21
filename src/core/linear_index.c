#include "linear_index.h"
#include <stdlib.h>

struct LinearIndex {
    Task** data;
    int    size;
    int    capacity;
};

LinearIndex* linear_create(int capacity) {
    if (capacity < 1) {
        capacity = 1;
    }
    LinearIndex* li = (LinearIndex*)malloc(sizeof(LinearIndex));
    if (li == NULL) {
        return NULL;
    }
    li->data = (Task**)malloc(sizeof(Task*) * (size_t)capacity);
    if (li->data == NULL) {
        free(li);
        return NULL;
    }
    li->size = 0;
    li->capacity = capacity;
    return li;
}

void linear_destroy(LinearIndex* li) {
    if (li == NULL) {
        return;
    }
    free(li->data); /* nao libera as Tasks */
    free(li);
}

void linear_insert(LinearIndex* li, Task* task) {
    if (li == NULL || task == NULL) {
        return;
    }
    if (li->size >= li->capacity) {
        int nova = li->capacity * 2;
        Task** novo = (Task**)realloc(li->data, sizeof(Task*) * (size_t)nova);
        if (novo == NULL) {
            return;
        }
        li->data = novo;
        li->capacity = nova;
    }
    li->data[li->size++] = task; /* simplesmente joga no fim, sem ordenar */
}

int linear_remove(LinearIndex* li, int id) {
    if (li == NULL) {
        return 0;
    }
    for (int i = 0; i < li->size; i++) {
        if (li->data[i]->id == id) {
            /* remove trocando pelo ultimo (ordem nao importa aqui) */
            li->data[i] = li->data[li->size - 1];
            li->size--;
            return 1;
        }
    }
    return 0;
}

int linear_range_query(const LinearIndex* li, Department dept,
                       int pmin, int pmax, Task** out, int max_out) {
    if (li == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    int count = 0;
    for (int i = 0; i < li->size && count < max_out; i++) {
        Task* tk = li->data[i];
        if (tk->department == dept &&
            tk->priority >= pmin && tk->priority <= pmax) {
            out[count++] = tk;
        }
    }
    return count;
}

int linear_size(const LinearIndex* li) {
    return li ? li->size : 0;
}
