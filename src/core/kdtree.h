#ifndef HOTEL_KDTREE_H
#define HOTEL_KDTREE_H

#include "task.h"

/* =============================================================
 *  kdtree.h - KD-Tree 2D (fora da ementa).
 *
 *  Papel no sistema: agrupar/comparar tarefas no espaco de 2
 *  dimensoes (tempo de execucao x prioridade). Usada para:
 *   - vizinho mais proximo (tarefa mais parecida);
 *   - k vizinhos mais proximos (base da operacao analitica 3,
 *     deteccao de tarefas atipicas/outliers).
 *
 *  O ponto de cada Task e (exec_time_sec, priority). A arvore
 *  alterna o eixo de corte por nivel (par = x, impar = y), dando
 *  busca de vizinho proximo bem melhor que forca bruta no caso medio.
 *
 *  Par de comparacao (Secao 6): bruteforce_nn, que calcula a
 *  distancia a TODOS os pontos a cada consulta.
 *
 *  Distancia usada: euclidiana ao quadrado (evita sqrt; a ordem
 *  relativa e a mesma, e e o que o benchmark compara).
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct KDTree KDTree;

KDTree* kdtree_create(void);
void    kdtree_destroy(KDTree* t);

/* Insere a Task usando (exec_time_sec, priority) como coordenadas. */
void  kdtree_insert(KDTree* t, Task* task);

/* Vizinho mais proximo do ponto (x, y). Preenche *out_dist com a
 * distancia euclidiana AO QUADRADO (se out_dist != NULL). NULL se vazia. */
Task* kdtree_nearest(const KDTree* t, double x, double y, double* out_dist);

/* k vizinhos mais proximos de (x, y), em ordem crescente de distancia.
 * Preenche out[] (Task*) e out_dists[] (dist^2) com ate k elementos e
 * retorna quantos foram encontrados (min(k, tamanho)). */
int   kdtree_k_nearest(const KDTree* t, double x, double y, int k,
                       Task** out, double* out_dists);

int   kdtree_size(const KDTree* t);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_KDTREE_H */
