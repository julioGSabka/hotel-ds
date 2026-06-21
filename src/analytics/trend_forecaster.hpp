#ifndef HOTEL_TREND_FORECASTER_HPP
#define HOTEL_TREND_FORECASTER_HPP

#include <vector>

extern "C" {
#include "../core/common.h"
}

/* =============================================================
 *  trend_forecaster.hpp - operacao analitica adicional #2 (Secao 8):
 *  previsao de tendencia por MEDIA MOVEL das chegadas, por depto.
 *  Header-only.
 *
 *  Ideia: o tempo e dividido em "baldes" (buckets) de duracao fixa
 *  (ex.: 1 hora). Para cada departamento contamos quantas tarefas
 *  chegaram em cada balde. A previsao do proximo balde e a media das
 *  chegadas dos ultimos 'window' baldes (Simple Moving Average) - um
 *  estimador classico e barato para series temporais com ruido.
 *
 *  Por que media movel e nao algo mais sofisticado: o objetivo aqui e
 *  prever carga de curto prazo (quantas tarefas esperar na proxima
 *  hora) para dimensionar funcionarios; a SMA e suficiente, explicavel
 *  na arguicao e O(window) por consulta.
 * ============================================================= */

class TrendForecaster {
public:
    /* bucketSeconds: duracao de cada balde; window: nº de baldes usados
     * na media movel. */
    TrendForecaster(double bucketSeconds = 3600.0, int window = 6)
        : bucket_seconds_(bucketSeconds > 0 ? bucketSeconds : 3600.0),
          window_(window > 0 ? window : 1),
          counts_((size_t)DEPT_COUNT) {}

    /* Registra a chegada de uma tarefa do depto 'd' no instante 'time'
     * (segundos). Cresce o vetor de baldes conforme necessario. */
    void recordArrival(Department d, double time) {
        if (d < 0 || d >= DEPT_COUNT) return;
        int idx = (int)(time / bucket_seconds_);
        if (idx < 0) idx = 0;
        std::vector<int>& v = counts_[(size_t)d];
        if ((int)v.size() <= idx) {
            v.resize((size_t)idx + 1, 0);
        }
        v[(size_t)idx]++;
    }

    /* Quantos baldes ja receberam contagem (tamanho da serie). */
    int bucketsRecorded(Department d) const {
        if (d < 0 || d >= DEPT_COUNT) return 0;
        return (int)counts_[(size_t)d].size();
    }

    /* Media movel das chegadas nos ultimos 'window' baldes preenchidos.
     * Esta tambem e a previsao para o proximo balde. */
    double movingAverage(Department d) const {
        if (d < 0 || d >= DEPT_COUNT) return 0.0;
        const std::vector<int>& v = counts_[(size_t)d];
        if (v.empty()) return 0.0;
        int fim = (int)v.size();
        int ini = fim - window_;
        if (ini < 0) ini = 0;
        long soma = 0;
        for (int i = ini; i < fim; i++) soma += v[(size_t)i];
        return (double)soma / (double)(fim - ini);
    }

    /* Previsao de chegadas no proximo balde (= media movel atual). */
    double forecastNextBucket(Department d) const {
        return movingAverage(d);
    }

    double bucketSeconds() const { return bucket_seconds_; }
    int    window() const { return window_; }

private:
    double bucket_seconds_;
    int    window_;
    /* counts_[dept][bucket] = nº de chegadas naquele balde. */
    std::vector<std::vector<int>> counts_;
};

#endif /* HOTEL_TREND_FORECASTER_HPP */
