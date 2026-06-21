#ifndef HOTEL_DATA_TREATMENT_HPP
#define HOTEL_DATA_TREATMENT_HPP

#include <vector>

extern "C" {
#include "../core/task.h"
}

/* =============================================================
 *  data_treatment.hpp - modulo de TRATAMENTO DE DADOS (rubric item 4),
 *  ligado a restricao R18 (Dados: ~10% das tarefas chegam corrompidas).
 *
 *  Decisao de projeto: a deteccao e por CONTEUDO, nao apenas pela flag
 *  'corrupted'. Num sistema real nao existiria uma flag dizendo "este
 *  dado esta errado"; entao validamos os campos (prioridade fora de
 *  1..5, tempo de execucao <= 0) e tratamos as tarefas invalidas com
 *  uma das tres estrategias abaixo. A flag 'corrupted' do gerador serve
 *  so para conferirmos a taxa de acerto da deteccao.
 *
 *  Estrategias (a escolha tem trade-offs a discutir no relatorio):
 *   - DISCARD   : descarta a tarefa invalida (perde informacao, mas o
 *                 pipeline so processa dado confiavel).
 *   - CORRECT   : corrige com valores padrao (mantem volume, mas insere
 *                 um valor "chutado").
 *   - QUARANTINE: separa as invalidas num fluxo a parte para revisao
 *                 manual (nao perde nem adultera, mas adia o problema).
 * ============================================================= */

namespace DataTreatment {

enum class Strategy { DISCARD, CORRECT, QUARANTINE };

struct Report {
    int total;              /* tarefas analisadas */
    int detected;           /* invalidas detectadas por conteudo */
    int corrected;          /* corrigidas (estrategia CORRECT) */
    int discarded;          /* descartadas (estrategia DISCARD) */
    int quarantined;        /* postas em quarentena (estrategia QUARANTINE) */
    int falseDetections;    /* detectadas invalidas mas SEM a flag corrupted */
    int missed;             /* tinham flag corrupted mas passaram na validacao */
};

/* Uma tarefa e valida se prioridade esta em 1..5 e exec_time_sec > 0. */
bool isValid(const Task* t);

/* Aplica a estrategia 's' sobre 'tasks'. Retorna o vetor LIMPO (tarefas
 * aptas a seguir no pipeline) e preenche 'report'. Para QUARANTINE, as
 * invalidas vao para 'quarantineOut' (se nao nulo). Nada e liberado:
 * a posse da memoria continua com quem chamou. */
std::vector<Task*> apply(const std::vector<Task*>& tasks, Strategy s,
                         Report& report,
                         std::vector<Task*>* quarantineOut = nullptr);

} /* namespace DataTreatment */

#endif /* HOTEL_DATA_TREATMENT_HPP */
