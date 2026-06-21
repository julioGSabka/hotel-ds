#ifndef HOTEL_COMMON_H
#define HOTEL_COMMON_H

/* =============================================================
 *  common.h - tipos compartilhados por todo o nucleo C.
 *
 *  O enum Department e a "espinha dorsal" do dominio: praticamente
 *  todas as estruturas indexam ou agrupam tarefas por departamento.
 *  Mantemos DEPT_COUNT como ultimo elemento para poder dimensionar
 *  vetores "um por departamento" com seguranca (ex.: um heap por depto).
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DEPT_LIMPEZA = 0,
    DEPT_MANUTENCAO,
    DEPT_GARAGEM,
    DEPT_LAVANDERIA,
    DEPT_SERVICO_QUARTO,
    DEPT_COZINHA,
    DEPT_COUNT          /* sentinela: numero de departamentos */
} Department;

/* Nome legivel do departamento (para logs/relatorio/GUI). */
const char* department_name(Department d);

/* Converte nome textual (vindo do .cfg) em enum.
 * Retorna DEPT_COUNT se o nome nao for reconhecido. */
Department department_from_name(const char* name);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_COMMON_H */
