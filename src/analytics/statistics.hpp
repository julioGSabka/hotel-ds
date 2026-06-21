#ifndef HOTEL_STATISTICS_HPP
#define HOTEL_STATISTICS_HPP

#include <vector>

extern "C" {
#include "../core/common.h"
#include "../core/task.h"
}

/* =============================================================
 *  statistics.hpp - operacao analitica adicional #1 (Secao 8).
 *
 *  Calcula, por departamento, estatisticas descritivas sobre as
 *  tarefas processadas: media e desvio-padrao do tempo de execucao e
 *  histograma de prioridades.
 *
 *  Decisao importante: tarefas marcadas como 'corrupted' sao IGNORADAS
 *  no calculo (seus campos foram propositalmente estragados pela
 *  restricao R18). Isso conecta a operacao analitica ao modulo de
 *  tratamento de dados e e um ponto a justificar no relatorio.
 * ============================================================= */

namespace Statistics {

struct DeptStats {
    Department dept;
    int        count;             /* tarefas validas (nao corrompidas) */
    int        corruptedSkipped;  /* quantas foram ignoradas por corrupcao */
    double     meanExec;          /* media do tempo de execucao (s) */
    double     stdExec;           /* desvio-padrao do tempo de execucao (s) */
    int        priorityHist[6];   /* indices 1..5 usados (0 nao usado) */
};

/* Uma DeptStats por departamento, na ordem do enum Department. */
std::vector<DeptStats> computeByDepartment(const std::vector<Task*>& tasks);

} /* namespace Statistics */

#endif /* HOTEL_STATISTICS_HPP */
