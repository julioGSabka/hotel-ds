#include "common.h"
#include <string.h>

/* Tabela de nomes alinhada com a ordem do enum Department.
 * Usamos os nomes "de chave" (sem acento) que aparecem no .cfg,
 * para que department_from_name() seja o inverso exato desta tabela. */
static const char* const DEPT_NAMES[DEPT_COUNT] = {
    "limpeza",
    "manutencao",
    "garagem",
    "lavanderia",
    "servico_quarto",
    "cozinha"
};

const char* department_name(Department d) {
    if (d < 0 || d >= DEPT_COUNT) {
        return "desconhecido";
    }
    return DEPT_NAMES[d];
}

Department department_from_name(const char* name) {
    if (name == NULL) {
        return DEPT_COUNT;
    }
    for (int i = 0; i < DEPT_COUNT; i++) {
        if (strcmp(name, DEPT_NAMES[i]) == 0) {
            return (Department)i;
        }
    }
    return DEPT_COUNT; /* nao reconhecido */
}
