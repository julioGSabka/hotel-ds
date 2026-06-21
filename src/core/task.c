#include "task.h"
#include <stdlib.h>

Task* task_create(int id, Department dept, int priority,
                  int exec_time_sec, double created_at) {
    Task* t = (Task*)malloc(sizeof(Task));
    if (t == NULL) {
        return NULL;
    }
    t->id            = id;
    t->department    = dept;
    t->employee_id   = -1;   /* ainda nao designada a ninguem */
    t->priority      = priority;
    t->exec_time_sec = exec_time_sec;
    t->created_at    = created_at;
    t->corrupted     = 0;
    t->parent_id     = -1;   /* tarefa raiz por padrao */
    return t;
}

void task_destroy(Task* t) {
    free(t); /* free(NULL) e seguro em C */
}
