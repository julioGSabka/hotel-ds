#ifndef HOTEL_SKIP_LIST_H
#define HOTEL_SKIP_LIST_H

#include "task.h"

/* =============================================================
 *  skip_list.h - indice ordenado probabilistico.
 *
 *  Papel no sistema: mesmo problema de range query da AVL —
 *  "todas as tarefas do depto X com prioridade entre pmin e pmax" —
 *  mas com uma ideia base completamente diferente: em vez de uma
 *  arvore balanceada por rotacoes (determinismo), usa listas ligadas
 *  em multiplas camadas onde cada elemento e promovido para camadas
 *  superiores com probabilidade 1/2 (aleatoriedade).
 *
 *  Analogia: imagine que a lista base tem todos os elementos em ordem.
 *  Acima dela ha "vias expressas" com menos paradas. A busca comeca
 *  na via mais rapida (mais alta) e desce quando ultrapassa o alvo.
 *  O resultado e O(log n) esperado sem nenhuma rotacao ou rebalanceamento.
 *
 *  Complexidade esperada:
 *    insert, remove, range_query inicial: O(log n) esperado
 *    iteracao do range_query: O(k) com k resultados
 *
 *  Usada em producao: Redis usa Skip List para seus Sorted Sets (ZSET).
 *
 *  Chave composta (identica a AVL):
 *    departamento ASC, prioridade ASC, created_at ASC, id ASC
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SkipList SkipList;

SkipList* skiplist_create(void);
void      skiplist_destroy(SkipList* sl);

void skiplist_insert(SkipList* sl, Task* task);

/* Remove a tarefa cuja chave composta bate exatamente.
 * Retorna 1 se removeu, 0 se nao encontrou. */
int  skiplist_remove(SkipList* sl, Department dept, int priority,
                     double created_at, int id);

int  skiplist_size(const SkipList* sl);
int  skiplist_levels(const SkipList* sl);  /* nivel maximo em uso (analogo ao avl_height) */

/* Range query: copia em out[] (ate max_out) as Task* do departamento
 * 'dept' com prioridade em [pmin, pmax].
 * Retorna quantas foram copiadas. */
int  skiplist_range_query(const SkipList* sl, Department dept,
                          int pmin, int pmax, Task** out, int max_out);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_SKIP_LIST_H */
