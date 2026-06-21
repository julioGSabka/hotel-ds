#ifndef HOTEL_EMPLOYEE_H
#define HOTEL_EMPLOYEE_H

#include "common.h"

/* =============================================================
 *  employee.h - funcionario de um departamento.
 *
 *  Modelo simples: cada funcionario pertence a um departamento e
 *  esta livre ou ocupado. free_at guarda o instante em que ele
 *  termina a tarefa atual, usado pelo loop de simulacao por eventos
 *  para liberar o funcionario na hora certa.
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Employee {
    int        id;
    Department department;
    int        busy;            /* 0 = livre, 1 = ocupado */
    int        current_task_id; /* id da tarefa atual; -1 se livre */
    double     free_at;         /* instante em que fica livre (segundos) */
} Employee;

Employee* employee_create(int id, Department dept);
void      employee_destroy(Employee* e);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_EMPLOYEE_H */
