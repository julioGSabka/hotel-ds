#ifndef HOTEL_AVL_TREE_H
#define HOTEL_AVL_TREE_H

#include "task.h"

/* =============================================================
 *  avl_tree.h - arvore AVL (binaria de busca balanceada).
 *
 *  Papel no sistema: indice ORDENADO por chave composta
 *  (departamento, prioridade, created_at, id) que permite consultas
 *  por faixa (range query): "todas as tarefas do depto X com
 *  prioridade entre pmin e pmax".
 *
 *  A AVL mantem a altura em O(log n) por rotacoes, garantindo busca,
 *  insercao e remocao em O(log n) no PIOR caso.
 *
 *  Par de comparacao (Secao 6): LinearIndex (vetor nao ordenado +
 *  varredura), que resolve o MESMO problema de range query de forma
 *  reconhecidamente pior - tambem e a restricao R21.
 *
 *  Chave composta e ordenacao: comparamos depto, depois prioridade,
 *  depois created_at, e por fim id (desempate final que garante
 *  unicidade da chave, evitando colisao entre tarefas identicas).
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AVLTree AVLTree;

AVLTree* avl_create(void);
void     avl_destroy(AVLTree* t);

void avl_insert(AVLTree* t, Task* task);
/* Remove a tarefa cuja chave composta bate exatamente. Retorna 1 se
 * removeu, 0 se nao encontrou. */
int  avl_remove(AVLTree* t, Department dept, int priority,
                double created_at, int id);

int  avl_height(const AVLTree* t);  /* altura atual (0 se vazia) */
int  avl_size(const AVLTree* t);

/* Range query: copia em out[] (ate max_out) as Task* do departamento
 * 'dept' com prioridade em [pmin, pmax], em ordem crescente de chave.
 * Retorna quantas foram copiadas. */
int  avl_range_query(const AVLTree* t, Department dept, int pmin, int pmax,
                     Task** out, int max_out);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_AVL_TREE_H */
