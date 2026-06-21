#ifndef HOTEL_TASK_H
#define HOTEL_TASK_H

#include "common.h"

/* =============================================================
 *  task.h - a unidade central de dados que circula pelo sistema.
 *
 *  Uma Task representa um servico do hotel. TODAS as estruturas do
 *  nucleo guardam apenas PONTEIROS para Task (Task*), nunca copias e
 *  nunca a posse da memoria (ver Secao 12 do CONTEXTO_PROJETO.md):
 *  a unica dona da memoria e a camada de orquestracao (C++).
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Task {
    int        id;             /* identificador unico */
    Department department;     /* departamento responsavel */
    int        employee_id;    /* funcionario designado; -1 = nao designada */
    int        priority;       /* prioridade 1..5 (5 = mais urgente) */
    int        exec_time_sec;  /* tempo estimado de execucao, em segundos */
    double     created_at;     /* instante de chegada (segundos simulados) */
    int        corrupted;      /* flag 0/1 - dado corrompido (restricao R18) */
    int        parent_id;      /* id da tarefa que gerou esta; -1 = raiz */
} Task;

/* Cria uma Task no heap. employee_id inicia em -1 (nao designada),
 * corrupted em 0 e parent_id em -1 (raiz). */
Task* task_create(int id, Department dept, int priority,
                  int exec_time_sec, double created_at);

/* Libera a memoria de uma Task. So deve ser chamada pela dona
 * (AssignmentEngine). Aceita NULL sem efeito. */
void task_destroy(Task* t);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_TASK_H */
