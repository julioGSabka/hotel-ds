#include "union_find.h"
#include <stdlib.h>

struct UnionFind {
    int* parent;
    int* rank;   /* limite superior da altura da arvore de cada raiz */
    int  n;
    int  count;  /* numero de conjuntos disjuntos */
};

UnionFind* uf_create(int n) {
    if (n < 1) {
        n = 1;
    }
    UnionFind* uf = (UnionFind*)malloc(sizeof(UnionFind));
    if (uf == NULL) {
        return NULL;
    }
    uf->parent = (int*)malloc(sizeof(int) * (size_t)n);
    uf->rank   = (int*)malloc(sizeof(int) * (size_t)n);
    if (uf->parent == NULL || uf->rank == NULL) {
        free(uf->parent);
        free(uf->rank);
        free(uf);
        return NULL;
    }
    for (int i = 0; i < n; i++) {
        uf->parent[i] = i; /* cada um e seu proprio pai */
        uf->rank[i] = 0;
    }
    uf->n = n;
    uf->count = n;
    return uf;
}

void uf_destroy(UnionFind* uf) {
    if (uf == NULL) {
        return;
    }
    free(uf->parent);
    free(uf->rank);
    free(uf);
}

int uf_find(UnionFind* uf, int x) {
    if (uf == NULL || x < 0 || x >= uf->n) {
        return -1;
    }
    /* Compressao de caminho: aponta cada no visitado direto para a raiz. */
    int raiz = x;
    while (uf->parent[raiz] != raiz) {
        raiz = uf->parent[raiz];
    }
    while (uf->parent[x] != raiz) {
        int prox = uf->parent[x];
        uf->parent[x] = raiz;
        x = prox;
    }
    return raiz;
}

void uf_union(UnionFind* uf, int a, int b) {
    if (uf == NULL) {
        return;
    }
    int ra = uf_find(uf, a);
    int rb = uf_find(uf, b);
    if (ra < 0 || rb < 0 || ra == rb) {
        return; /* ja estao juntos ou indice invalido */
    }
    /* Uniao por rank: a arvore mais baixa passa a apontar para a mais alta. */
    if (uf->rank[ra] < uf->rank[rb]) {
        uf->parent[ra] = rb;
    } else if (uf->rank[ra] > uf->rank[rb]) {
        uf->parent[rb] = ra;
    } else {
        uf->parent[rb] = ra;
        uf->rank[ra]++;
    }
    uf->count--;
}

int uf_connected(UnionFind* uf, int a, int b) {
    if (uf == NULL) {
        return 0;
    }
    int ra = uf_find(uf, a);
    int rb = uf_find(uf, b);
    return (ra >= 0 && ra == rb) ? 1 : 0;
}

int uf_count(const UnionFind* uf) {
    return uf ? uf->count : 0;
}
