#ifndef HOTEL_LINEAR_INDEX_H
#define HOTEL_LINEAR_INDEX_H

#include "task.h"

/* =============================================================
 *  linear_index.h - baseline INGENUO da AVL (Secao 6) e tambem a
 *  restricao algoritmica R21.
 *
 *  Guarda as Task* num vetor SEM ordem. Toda operacao de busca/range
 *  varre o vetor inteiro: O(n). Serve exatamente para mostrar, no
 *  benchmark, o ganho da AVL (O(log n)) para o MESMO problema de
 *  indexacao ordenada e consulta por faixa.
 *
 *  Interface deliberadamente equivalente a da AVL para o benchmark
 *  ser justo (mesmas entradas, mesmas saidas, implementacao pior).
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LinearIndex LinearIndex;

LinearIndex* linear_create(int capacity);
void         linear_destroy(LinearIndex* li);

void linear_insert(LinearIndex* li, Task* task);
int  linear_remove(LinearIndex* li, int id);  /* por id; 1 se removeu */

/* Mesma semantica do avl_range_query, mas por varredura O(n). A ordem
 * de saida NAO e garantida (vetor nao ordenado) - o que importa para o
 * benchmark e o conjunto retornado e o custo, nao a ordem. */
int  linear_range_query(const LinearIndex* li, Department dept,
                        int pmin, int pmax, Task** out, int max_out);

int  linear_size(const LinearIndex* li);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_LINEAR_INDEX_H */
