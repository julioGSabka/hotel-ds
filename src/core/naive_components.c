#include "naive_components.h"
#include <stdlib.h>
#include <string.h>

/* Armazena apenas a lista de arestas; o grafo de adjacencia e a BFS
 * sao reconstruidos a cada consulta - exatamente o custo que queremos
 * evidenciar contra o Union-Find. */
struct NaiveComponents {
    int  n;
    int* edge_a;
    int* edge_b;
    int  num_edges;
    int  cap_edges;
};

NaiveComponents* nc_create(int n) {
    if (n < 1) {
        n = 1;
    }
    NaiveComponents* nc = (NaiveComponents*)malloc(sizeof(NaiveComponents));
    if (nc == NULL) {
        return NULL;
    }
    nc->n = n;
    nc->cap_edges = 8;
    nc->num_edges = 0;
    nc->edge_a = (int*)malloc(sizeof(int) * (size_t)nc->cap_edges);
    nc->edge_b = (int*)malloc(sizeof(int) * (size_t)nc->cap_edges);
    if (nc->edge_a == NULL || nc->edge_b == NULL) {
        free(nc->edge_a);
        free(nc->edge_b);
        free(nc);
        return NULL;
    }
    return nc;
}

void nc_destroy(NaiveComponents* nc) {
    if (nc == NULL) {
        return;
    }
    free(nc->edge_a);
    free(nc->edge_b);
    free(nc);
}

void nc_add_edge(NaiveComponents* nc, int a, int b) {
    if (nc == NULL || a < 0 || b < 0 || a >= nc->n || b >= nc->n) {
        return;
    }
    if (nc->num_edges >= nc->cap_edges) {
        int nova = nc->cap_edges * 2;
        int* na = (int*)realloc(nc->edge_a, sizeof(int) * (size_t)nova);
        int* nb = (int*)realloc(nc->edge_b, sizeof(int) * (size_t)nova);
        if (na == NULL || nb == NULL) {
            free(na); /* se um deu certo e o outro nao, evita vazamento parcial */
            free(nb);
            return;
        }
        nc->edge_a = na;
        nc->edge_b = nb;
        nc->cap_edges = nova;
    }
    nc->edge_a[nc->num_edges] = a;
    nc->edge_b[nc->num_edges] = b;
    nc->num_edges++;
}

/* BFS a partir de 'start' marcando todos os alcancaveis em visited[].
 * Reconstroi a vizinhanca varrendo a lista de arestas (sem montar lista
 * de adjacencia persistente - de proposito, e o baseline ingenuo). */
static void bfs(const NaiveComponents* nc, int start, int* visited) {
    int* fila = (int*)malloc(sizeof(int) * (size_t)nc->n);
    if (fila == NULL) {
        return;
    }
    int ini = 0, fim = 0;
    fila[fim++] = start;
    visited[start] = 1;
    while (ini < fim) {
        int u = fila[ini++];
        for (int e = 0; e < nc->num_edges; e++) {
            int v = -1;
            if (nc->edge_a[e] == u) v = nc->edge_b[e];
            else if (nc->edge_b[e] == u) v = nc->edge_a[e];
            if (v >= 0 && !visited[v]) {
                visited[v] = 1;
                fila[fim++] = v;
            }
        }
    }
    free(fila);
}

int nc_connected(NaiveComponents* nc, int a, int b) {
    if (nc == NULL || a < 0 || b < 0 || a >= nc->n || b >= nc->n) {
        return 0;
    }
    if (a == b) {
        return 1;
    }
    int* visited = (int*)calloc((size_t)nc->n, sizeof(int));
    if (visited == NULL) {
        return 0;
    }
    bfs(nc, a, visited);
    int res = visited[b];
    free(visited);
    return res ? 1 : 0;
}

int nc_count(NaiveComponents* nc) {
    if (nc == NULL) {
        return 0;
    }
    int* visited = (int*)calloc((size_t)nc->n, sizeof(int));
    if (visited == NULL) {
        return 0;
    }
    int componentes = 0;
    for (int i = 0; i < nc->n; i++) {
        if (!visited[i]) {
            componentes++;
            bfs(nc, i, visited); /* nova BFS para cada componente nao visitado */
        }
    }
    free(visited);
    return componentes;
}
