#ifndef HOTEL_NAIVE_COMPONENTS_H
#define HOTEL_NAIVE_COMPONENTS_H

/* =============================================================
 *  naive_components.h - baseline INGENUO do Union-Find (Secao 6).
 *
 *  Guarda a lista de arestas (pares unidos) e, a CADA consulta de
 *  conectividade ou contagem de componentes, refaz uma BFS "do zero"
 *  sobre um grafo construido na hora. Custo por consulta: O(V + E).
 *
 *  Serve para evidenciar no benchmark o ganho do Union-Find, que
 *  responde a MESMA pergunta em tempo quase-constante amortizado.
 *  A interface espelha a do union_find para comparacao justa.
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NaiveComponents NaiveComponents;

NaiveComponents* nc_create(int n);
void             nc_destroy(NaiveComponents* nc);

void nc_add_edge(NaiveComponents* nc, int a, int b);   /* registra a aresta */
int  nc_connected(NaiveComponents* nc, int a, int b);  /* BFS a cada chamada */
int  nc_count(NaiveComponents* nc);                    /* componentes via BFS */

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_NAIVE_COMPONENTS_H */
