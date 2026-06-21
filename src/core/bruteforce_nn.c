#include "bruteforce_nn.h"
#include <stdlib.h>

struct BruteForceNN {
    Task** data;
    int    size;
    int    capacity;
};

BruteForceNN* bfnn_create(int capacity) {
    if (capacity < 1) {
        capacity = 1;
    }
    BruteForceNN* b = (BruteForceNN*)malloc(sizeof(BruteForceNN));
    if (b == NULL) {
        return NULL;
    }
    b->data = (Task**)malloc(sizeof(Task*) * (size_t)capacity);
    if (b->data == NULL) {
        free(b);
        return NULL;
    }
    b->size = 0;
    b->capacity = capacity;
    return b;
}

void bfnn_destroy(BruteForceNN* b) {
    if (b == NULL) {
        return;
    }
    free(b->data); /* nao libera as Tasks */
    free(b);
}

void bfnn_insert(BruteForceNN* b, Task* task) {
    if (b == NULL || task == NULL) {
        return;
    }
    if (b->size >= b->capacity) {
        int nova = b->capacity * 2;
        Task** novo = (Task**)realloc(b->data, sizeof(Task*) * (size_t)nova);
        if (novo == NULL) {
            return;
        }
        b->data = novo;
        b->capacity = nova;
    }
    b->data[b->size++] = task;
}

Task* bfnn_nearest(const BruteForceNN* b, double x, double y, double* out_dist) {
    if (b == NULL || b->size == 0) {
        return NULL;
    }
    Task* melhor = NULL;
    double melhor_d = 1e300;
    for (int i = 0; i < b->size; i++) {
        double px = (double)b->data[i]->exec_time_sec;
        double py = (double)b->data[i]->priority;
        double dx = x - px;
        double dy = y - py;
        double d = dx * dx + dy * dy; /* mesma metrica da KD-Tree */
        if (d < melhor_d) {
            melhor_d = d;
            melhor = b->data[i];
        }
    }
    if (out_dist != NULL) {
        *out_dist = melhor_d;
    }
    return melhor;
}

int bfnn_size(const BruteForceNN* b) {
    return b ? b->size : 0;
}
