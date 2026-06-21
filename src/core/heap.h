#ifndef HOTEL_HEAP_H
#define HOTEL_HEAP_H

#include "task.h"

/* =============================================================
 *  heap.h - heap binario maximo (fila de prioridade).
 *
 *  Papel no sistema: fila de tarefas pendentes (uma instancia por
 *  departamento). O "maximo" e a tarefa mais urgente.
 *
 *  Criterio de ordenacao (estavel e justo):
 *    1) maior priority vem primeiro;
 *    2) em empate de priority, menor created_at vem primeiro (FIFO,
 *       quem chegou antes e atendido antes).
 *  Esse desempate por created_at e o ponto delicado testado no
 *  smoke test: sem ele, tarefas de mesma prioridade sairiam em
 *  ordem arbitraria.
 *
 *  Baseline ingenuo p/ benchmark (Secao 6): heap_naive_find_max_index,
 *  que acha o maximo por varredura linear O(n).
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Heap Heap;

Heap* heap_create(int capacity);
void  heap_destroy(Heap* h);

void  heap_push(Heap* h, Task* t);  /* O(log n) */
Task* heap_pop(Heap* h);            /* remove e retorna o mais urgente; NULL se vazio */
Task* heap_peek(const Heap* h);     /* olha o mais urgente sem remover; NULL se vazio */

int   heap_size(const Heap* h);
int   heap_is_empty(const Heap* h);

/* Baseline ingenuo: varredura linear no vetor arr[0..n-1] devolvendo
 * o indice da tarefa mais urgente, com o MESMO criterio do heap.
 * Retorna -1 se n <= 0. Usado so para comparacao de desempenho. */
int   heap_naive_find_max_index(Task** arr, int n);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_HEAP_H */
