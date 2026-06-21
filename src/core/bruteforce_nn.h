#ifndef HOTEL_BRUTEFORCE_NN_H
#define HOTEL_BRUTEFORCE_NN_H

#include "task.h"

/* =============================================================
 *  bruteforce_nn.h - baseline INGENUO da KD-Tree (Secao 6).
 *
 *  Guarda as Task* num vetor e, para achar o vizinho mais proximo,
 *  calcula a distancia a TODOS os pontos: O(n) por consulta. Usa
 *  exatamente o mesmo ponto (exec_time_sec, priority) e a mesma
 *  distancia (euclidiana ao quadrado) da KD-Tree, para o benchmark
 *  comparar so o custo de busca, nao a definicao do problema.
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BruteForceNN BruteForceNN;

BruteForceNN* bfnn_create(int capacity);
void          bfnn_destroy(BruteForceNN* b);

void  bfnn_insert(BruteForceNN* b, Task* task);
/* Vizinho mais proximo de (x, y); *out_dist recebe a dist^2. NULL se vazio. */
Task* bfnn_nearest(const BruteForceNN* b, double x, double y, double* out_dist);

int   bfnn_size(const BruteForceNN* b);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_BRUTEFORCE_NN_H */
