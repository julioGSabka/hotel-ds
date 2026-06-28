#ifndef HOTEL_CHART_GENERATOR_HPP
#define HOTEL_CHART_GENERATOR_HPP

#include <string>
#include <vector>
#include "benchmark_runner.hpp"

/* =============================================================
 *  chart_generator.hpp - gerador de graficos via gnuplot.
 *
 *  Produz PNGs em 'charts/' para:
 *    - 4 pares de benchmark: tempo (insert/query/remove) + us/op + referencia teorica
 *    - graficos cruzados: memoria (por par de comparacao) e colisoes/item
 *    - 5 restricoes: R2, R9, R12, R18, R21
 *
 *  Requer gnuplot no PATH (instalavel: pacman -S mingw-w64-ucrt-x86_64-gnuplot).
 * ============================================================= */

struct RestrictionChartData {
    /* R2 - Memoria (multi-rodada, todos os departamentos) */
    int    r2_n                 = 0;
    int    r2_limite            = 0;
    int    r2_runs              = 0;
    double r2_pico_sem_teto_avg = 0.0;   /* pico total medio (sem teto) */
    double r2_pico_com_teto_avg = 0.0;   /* pico total medio (com teto) */
    double r2_admissoes_avg     = 0.0;   /* admitidas via overflow (media/rodada) */
    double r2_espera_media_avg  = 0.0;   /* espera media por tarefa (media das rodadas) */
    double r2_espera_max_avg    = 0.0;   /* espera max por rodada (media) */
    double r2_espera_max_abs    = 0.0;   /* espera max absoluta (pior rodada) */
    double r2_pico_dept_sem[6]  = {};    /* pico medio por departamento — sem teto */
    double r2_pico_dept_com[6]  = {};    /* pico medio por departamento — com teto */

    /* R9 - Processamento (multi-rodada) */
    long   r9_tarefas_base       = 0;    /* media de tarefas completadas — baseline */
    long   r9_tarefas_ampl       = 0;    /* media de tarefas completadas — amplificado */
    long   r9_pico_base          = 0;    /* media do pico de fila — baseline */
    long   r9_pico_ampl          = 0;    /* media do pico de fila — amplificado */
    int    r9_extras             = 0;    /* media de tarefas extras inseridas no pico */
    double r9_mult               = 0.0;
    int    r9_runs               = 0;
    double r9_finalday_base_avg  = 0.0;  /* tempo simulado de conclusao (dias) — baseline */
    double r9_finalday_ampl_avg  = 0.0;  /* tempo simulado de conclusao (dias) — amplificado */
    double r9_wallclock_base_ms  = 0.0;  /* wall-clock da simulacao (ms) — baseline */
    double r9_wallclock_ampl_ms  = 0.0;  /* wall-clock da simulacao (ms) — amplificado */

    /* R12 - Latencia (multi-rodada, simulacao completa do hotel) */
    int    r12_n               = 0;    /* tarefas originais por rodada */
    int    r12_lat_ms          = 0;    /* latencia por conclusao (ms) */
    int    r12_runs            = 0;
    double r12_completions_avg = 0.0;  /* media de conclusoes (orig + filhas) */
    double r12_wall_sem_avg    = 0.0;  /* wall-clock sem latencia (ms) */
    double r12_wall_com_avg    = 0.0;  /* wall-clock com latencia (ms) */
    double r12_overhead_avg    = 0.0;  /* overhead medido = com - sem (ms) */
    double r12_expected_avg    = 0.0;  /* overhead esperado = conclusoes x lat_ms */

    /* R18 - Dados */
    int r18_total           = 0;
    int r18_corrompidas     = 0;
    int r18_det_discard     = 0;
    int r18_discarded       = 0;
    int r18_det_quarantine  = 0;
    int r18_quarantined     = 0;
    int r18_det_correct     = 0;
    int r18_corrected       = 0;
    int r18_falsos_pos      = 0;
    int r18_perdidas        = 0;

    /* R21 - Algoritmica (multi-rodada) */
    int    r21_n             = 0;
    int    r21_q             = 0;
    int    r21_runs          = 0;
    double r21_avl_ms        = 0.0;   /* media das rodadas */
    double r21_skip_ms       = 0.0;   /* media das rodadas */
    double r21_linear_ms     = 0.0;   /* media das rodadas */
    double r21_avl_ms_min    = 0.0;
    double r21_avl_ms_max    = 0.0;
    double r21_avl_ms_std    = 0.0;
    double r21_skip_ms_min   = 0.0;
    double r21_skip_ms_max   = 0.0;
    double r21_skip_ms_std   = 0.0;
    double r21_lin_ms_min    = 0.0;
    double r21_lin_ms_max    = 0.0;
    double r21_lin_ms_std    = 0.0;
    double r21_ratio_sl_avg  = 0.0;   /* media de skip_ms/avl_ms por rodada */
    double r21_ratio_lin_avg = 0.0;   /* media de lin_ms/avl_ms por rodada */
};

class ChartGenerator {
public:
    explicit ChartGenerator(const std::string& outputDir = "charts");

    void generateBenchmarkCharts(const std::vector<BenchmarkRow>& rows) const;
    void generateRestrictionCharts(const RestrictionChartData& d) const;

private:
    std::string dir_;

    std::string p(const std::string& name) const;
    bool gnuplot(const std::string& script) const;

    void chartTempo(const std::string& pair,
                    const std::vector<BenchmarkRow>& rows) const;
    void chartMicros(const std::string& pair,
                     const std::vector<BenchmarkRow>& rows) const;
    void chartMemoria(const std::vector<BenchmarkRow>& rows) const;
    void chartColisoes(const std::vector<BenchmarkRow>& rows) const;

    void chartR2(const RestrictionChartData& d) const;
    void chartR9(const RestrictionChartData& d) const;
    void chartR12(const RestrictionChartData& d) const;
    void chartR18(const RestrictionChartData& d) const;
    void chartR21(const RestrictionChartData& d) const;
};

#endif /* HOTEL_CHART_GENERATOR_HPP */
