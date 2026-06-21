#ifndef HOTEL_RESTRICTION_SCENARIOS_HPP
#define HOTEL_RESTRICTION_SCENARIOS_HPP

#include <thread>
#include <chrono>
#include <cmath>
#include "../engine/config_loader.hpp"

/* =============================================================
 *  restriction_scenarios.hpp - parametros e helpers das 5 restricoes
 *  exigidas pelo enunciado (1 por categoria - ver Secao 7). Header-only.
 *
 *  Cada categoria tem UMA restricao:
 *   - Memoria         R2  : limite maximo da fila de pendentes.
 *   - Processamento   R9  : multiplicador de carga em horario de pico.
 *   - Latencia        R12 : atraso artificial simulando banco lento.
 *   - Dados           R18 : taxa de corrupcao de tarefas.
 *   - Algoritmica     R21 : trocar a AVL pelo indice linear ingenuo.
 *
 *  Esta classe centraliza SO os parametros e as funcoes-gatilho; a
 *  integracao de cada uma ao loop de simulacao e um passo separado
 *  (Secao 11, passo 6).
 * ============================================================= */

struct RestrictionParams {
    int    r2_max_queue_size  = 2000;   /* Memoria */
    double r9_peak_multiplier = 4.0;    /* Processamento */
    int    r12_db_latency_ms  = 500;    /* Latencia */
    double r18_corruption_rate = 0.10;  /* Dados */
    bool   r21_use_naive_index = false; /* Algoritmica/Estrutural */

    void loadFromConfig(const ConfigLoader& cfg) {
        r2_max_queue_size   = cfg.getInt("restriction.r2_max_queue_size", 2000);
        r9_peak_multiplier  = cfg.getDouble("restriction.r9_peak_multiplier", 4.0);
        r12_db_latency_ms   = cfg.getInt("restriction.r12_db_latency_ms", 500);
        r18_corruption_rate = cfg.getDouble("restriction.r18_corruption_rate", 0.10);
        r21_use_naive_index = cfg.getBool("restriction.r21_use_naive_index", false);
    }
};

namespace Restrictions {

/* R2 (Memoria): a fila de pendentes estourou o teto configurado?
 * Quando true, o loop deve descartar/rejeitar tarefas de baixa
 * prioridade ate a fila caber de novo no limite. */
inline bool exceedsMemoryLimit(int currentQueueSize, const RestrictionParams& p) {
    return currentQueueSize > p.r2_max_queue_size;
}

/* R9 (Processamento): em horario de pico, a taxa de chegada e
 * multiplicada, sobrecarregando o sistema. Retorna a taxa efetiva. */
inline double applyPeakLoad(double baseRate, bool isPeakHour,
                            const RestrictionParams& p) {
    return isPeakHour ? baseRate * p.r9_peak_multiplier : baseRate;
}

/* Considera "pico" um intervalo do dia (ex.: 11h-14h e 18h-21h), a
 * partir do instante simulado em segundos. */
inline bool isPeakHour(double simulatedSeconds) {
    double horaDoDia = std::fmod(simulatedSeconds / 3600.0, 24.0);
    return (horaDoDia >= 11.0 && horaDoDia < 14.0) ||
           (horaDoDia >= 18.0 && horaDoDia < 21.0);
}

/* R12 (Latencia): atraso artificial simulando uma persistencia lenta.
 * Deve ser chamado no caminho de "salvar no banco" de uma conclusao.
 * ATENCAO: bloqueia de verdade - usar so em cenarios de teste de
 * latencia, nunca na simulacao rapida padrao. */
inline void simulateDbLatency(const RestrictionParams& p) {
    if (p.r12_db_latency_ms > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(p.r12_db_latency_ms));
    }
}

/* R21 (Algoritmica): qual indice ordenado reportar como "de producao"?
 * true = indice linear ingenuo (pior), false = AVL (padrao). Ambos sao
 * sempre mantidos em paralelo; esta flag so decide qual e o oficial num
 * cenario de teste estrutural. */
inline bool useNaiveIndex(const RestrictionParams& p) {
    return p.r21_use_naive_index;
}

} /* namespace Restrictions */

#endif /* HOTEL_RESTRICTION_SCENARIOS_HPP */
