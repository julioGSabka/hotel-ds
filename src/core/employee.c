#include "employee.h"
#include <stdlib.h>

Employee* employee_create(int id, Department dept) {
    Employee* e = (Employee*)malloc(sizeof(Employee));
    if (e == NULL) {
        return NULL;
    }
    e->id              = id;
    e->department      = dept;
    e->busy            = 0;   /* comeca livre */
    e->current_task_id = -1;
    e->free_at         = 0.0;
    return e;
}

void employee_destroy(Employee* e) {
    free(e);
}
