/* =============================================================
 *  chart_generator.cpp - gera PNGs via gnuplot.
 *
 *  Cada funcao publica constroi um script gnuplot como string e o
 *  envia pelo stdin de um processo gnuplot aberto com popen/pipe.
 *  Nao ha dependencia de biblioteca C++ extra — so gnuplot no PATH.
 * ============================================================= */

#include "chart_generator.hpp"

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <sstream>
#include <map>
#include <vector>
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

/* ---- estruturas auxiliares ---- */

struct MetricPoint {
    double insert_ms = 0, remove_ms = 0, query_ms = 0;
    double us = 0, mem = 0, coll = 0;
};

struct StructsAtN {
    int n = 0;
    std::vector<MetricPoint> m; /* m[i] = metricas de PAIR_STRUCTS[pair][i] */
};

/* Estruturas de cada par (ordem: avancada, [extra], ingenua). */
static const std::map<std::string, std::vector<std::string>> PAIR_STRUCTS = {
    {"lookup",       {"hash_table",  "cuckoo_hash"}},
    {"range",        {"avl_tree",    "skip_list",    "linear_index"}},
    {"connectivity", {"union_find",  "naive_components"}},
    {"nearest",      {"kdtree",      "bruteforce_nn"}},
    {"findmax",      {"heap",        "linear_scan"}},
};

/* Complexidade teorica por estrutura (mesmo indice que PAIR_STRUCTS).
 * 1=O(1), 2=O(log n), 3=O(n), 6=O(sqrt n). */
static const std::map<std::string, std::vector<int>> COMPLEXITY = {
    {"lookup",       {1, 1}},
    {"range",        {2, 2, 3}},
    {"connectivity", {1, 3}},
    {"nearest",      {6, 3}},
    {"findmax",      {2, 3}},
};

static const char* complexLabel(int c) {
    switch (c) {
        case 1: return "O(1)";
        case 2: return "O(log n)";
        case 3: return "O(n)";
        case 6: return "O(sqrt n)";
    }
    return "O(?)";
}

static double refVal(double x, int c, double x0, double y0) {
    if (x0 <= 0.0 || y0 <= 0.0) return y0;
    switch (c) {
        case 1: return y0;
        case 2: return (x0 > 1) ? y0 * std::log2(x) / std::log2(x0) : y0;
        case 3: return y0 * x / x0;
        case 6: return y0 * std::sqrt(x) / std::sqrt(x0);
    }
    return y0;
}

/* ---------------------------------------------------------------- */

ChartGenerator::ChartGenerator(const std::string& outputDir) : dir_(outputDir) {
    fs::create_directories(dir_);
}

std::string ChartGenerator::p(const std::string& name) const {
    return dir_ + "/" + name;
}

bool ChartGenerator::gnuplot(const std::string& script) const {
    FILE* gp = popen("gnuplot", "w");
    if (!gp) {
        std::fprintf(stderr, "[chart] AVISO: gnuplot nao encontrado no PATH.\n"
                     "  Instale: pacman -S mingw-w64-ucrt-x86_64-gnuplot\n");
        return false;
    }
    std::fwrite(script.c_str(), 1, script.size(), gp);
    int ret = pclose(gp);
    return ret == 0;
}

/* ---- extrai pontos ordenados por n para um par (N estruturas) ---- */
static std::vector<StructsAtN> extractStructs(const std::string& pair,
                                              const std::vector<BenchmarkRow>& rows) {
    auto it = PAIR_STRUCTS.find(pair);
    if (it == PAIR_STRUCTS.end()) return {};
    const auto& structs = it->second;
    size_t S = structs.size();

    std::map<std::string, size_t> idx;
    for (size_t i = 0; i < S; i++) idx[structs[i]] = i;

    std::map<int, StructsAtN> byN;
    for (const auto& r : rows) {
        if (r.pair != pair) continue;
        auto sit = idx.find(r.structure);
        if (sit == idx.end()) continue;

        StructsAtN& pt = byN[r.n];
        pt.n = r.n;
        if (pt.m.size() < S) pt.m.resize(S);

        MetricPoint& mp = pt.m[sit->second];
        mp.insert_ms = r.insert_ms;
        mp.remove_ms = r.remove_ms;
        mp.query_ms  = r.query_ms;
        mp.us        = r.query_us_op;
        mp.mem       = r.memory_kb;
        mp.coll      = r.collision_rate;
    }

    std::vector<StructsAtN> pts;
    pts.reserve(byN.size());
    for (auto& kv : byN) {
        if (kv.second.m.size() < S) kv.second.m.resize(S);
        pts.push_back(std::move(kv.second));
    }
    return pts;
}

/* ============================================================
 * Benchmark chart 1 por par: insert + query + remove (ms vs n)
 * ============================================================ */
void ChartGenerator::chartTempo(const std::string& pair,
                                const std::vector<BenchmarkRow>& rows) const {
    auto it = PAIR_STRUCTS.find(pair);
    if (it == PAIR_STRUCTS.end()) return;
    const auto& structs = it->second;
    int S = (int)structs.size();

    auto pts = extractStructs(pair, rows);
    if (pts.empty()) return;

    std::ostringstream oss;
    oss << "$D << EOD\n# n";
    for (const auto& s : structs)
        oss << " " << s << "_ins " << s << "_qry " << s << "_rm";
    oss << "\n";
    for (const auto& pt : pts) {
        oss << pt.n;
        for (int i = 0; i < S; i++) {
            const MetricPoint& m = (i < (int)pt.m.size()) ? pt.m[i] : MetricPoint{};
            oss << " " << m.insert_ms << " " << m.query_ms << " " << m.remove_ms;
        }
        oss << "\n";
    }
    oss << "EOD\n";

    static const int colors[] = {1, 2, 3, 4};
    static const int ptsym[]  = {7, 5, 9, 11};

    oss << "set terminal png size 960,540 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_" + pair + "_tempo.png") << "\"\n"
        << "set title \"" << pair << " - Insercao, Consulta e Remocao\"\n"
        << "set xlabel \"n (tamanho do dataset)\"\n"
        << "set ylabel \"Tempo (ms)\"\n"
        << "set grid\n"
        << "set key outside right top font \",9\"\n"
        << "set style data linespoints\n"
        << "plot ";

    for (int i = 0; i < S; i++) {
        int col_ins = 2 + i * 3;
        int col_qry = col_ins + 1;
        int col_rm  = col_ins + 2;
        int lc = colors[i % 4];
        int pt = ptsym[i % 4];
        const std::string& s = structs[i];
        if (i > 0) oss << ", \\\n     ";
        oss << "$D using 1:" << col_ins << " title \"" << s << " insert\" lw 2 pt " << pt << " lc " << lc
            << ", \\\n     $D using 1:" << col_qry << " title \"" << s << " query\"  lw 2 pt " << pt << " lc " << lc << " dt 2"
            << ", \\\n     $D using 1:" << col_rm  << " title \"" << s << " remove\" lw 2 pt " << pt << " lc " << lc << " dt 3";
    }
    oss << "\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_%s_tempo.png\n", pair.c_str());
}

/* ============================================================
 * Benchmark chart 2 por par: us/op + linha de referencia teorica
 * ============================================================ */
void ChartGenerator::chartMicros(const std::string& pair,
                                 const std::vector<BenchmarkRow>& rows) const {
    auto it = PAIR_STRUCTS.find(pair);
    if (it == PAIR_STRUCTS.end()) return;
    const auto& structs = it->second;
    int S = (int)structs.size();

    auto cit = COMPLEXITY.find(pair);
    std::vector<int> comps = (cit != COMPLEXITY.end()) ? cit->second
                                                       : std::vector<int>(S, 3);

    auto pts = extractStructs(pair, rows);
    if (pts.empty()) return;

    double x0 = (double)pts[0].n;
    std::vector<double> y0(S);
    for (int i = 0; i < S; i++) {
        const MetricPoint& m = (i < (int)pts[0].m.size()) ? pts[0].m[i] : MetricPoint{};
        y0[i] = m.us > 0 ? m.us : 1.0;
    }

    std::ostringstream oss;
    oss << "$D << EOD\n# n";
    for (const auto& s : structs) oss << " " << s << "_us " << s << "_ref";
    oss << "\n";
    for (const auto& pt : pts) {
        double x = (double)pt.n;
        oss << pt.n;
        for (int i = 0; i < S; i++) {
            const MetricPoint& m = (i < (int)pt.m.size()) ? pt.m[i] : MetricPoint{};
            int c = (i < (int)comps.size()) ? comps[i] : 3;
            oss << " " << m.us << " " << refVal(x, c, x0, y0[i]);
        }
        oss << "\n";
    }
    oss << "EOD\n";

    static const int colors[] = {1, 2, 3, 4};
    static const int ptsym[]  = {7, 5, 9, 11};

    oss << "set terminal png size 960,540 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_" + pair + "_us_op.png") << "\"\n"
        << "set title \"" << pair << " - Microssegundos por op + referencia teorica\"\n"
        << "set xlabel \"n (tamanho)\"\n"
        << "set ylabel \"us / operacao\"\n"
        << "set grid\n"
        << "set logscale x 10\n"
        << "set key outside right top font \",9\"\n"
        << "set style data linespoints\n"
        << "plot ";

    for (int i = 0; i < S; i++) {
        int col_us  = 2 + i * 2;
        int col_ref = col_us + 1;
        int lc = colors[i % 4];
        int pt = ptsym[i % 4];
        int c  = (i < (int)comps.size()) ? comps[i] : 3;
        const std::string& s = structs[i];
        if (i > 0) oss << ", \\\n     ";
        oss << "$D using 1:" << col_us  << " title \"" << s << " (medido)\" lw 2 pt " << pt << " lc " << lc
            << ", \\\n     $D using 1:" << col_ref << " title \"" << complexLabel(c) << " ref " << s << "\" lw 1 dt 2 lc " << lc << " pt 0";
    }
    oss << "\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_%s_us_op.png\n", pair.c_str());
}

/* ============================================================
 * Memoria: todas as estruturas no maior n medido
 * ============================================================ */
void ChartGenerator::chartMemoria(const std::vector<BenchmarkRow>& rows) const {
    if (rows.empty()) return;

    int maxN = 0;
    for (const auto& r : rows) if (r.n > maxN) maxN = r.n;

    std::map<std::string, double> mem;
    for (const auto& r : rows) {
        if (r.n == maxN) mem[r.structure] = r.memory_kb;
    }
    if (mem.empty()) return;

    std::ostringstream oss;
    oss << "set terminal png size 920,540 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_memoria.png") << "\"\n"
        << "set title \"Uso de Memoria Estimado (n=" << maxN << ")\"\n"
        << "set ylabel \"Memoria (KB)\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.9\n"
        << "set grid ytics\n"
        << "set xtics rotate by -30\n"
        << "set key off\n"
        << "$D << EOD\n# estrutura memoria_kb\n";
    for (const auto& kv : mem)
        oss << "\"" << kv.first << "\" " << kv.second << "\n";
    oss << "EOD\n";
    oss << "plot $D using 2:xticlabels(1) notitle lc rgb \"#4472C4\"\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_memoria.png\n");
}

/* ============================================================
 * Taxa de colisoes (hash_table) e rehashes (cuckoo) vs n
 * ============================================================ */
void ChartGenerator::chartColisoes(const std::vector<BenchmarkRow>& rows) const {
    std::map<int, std::pair<double,double>> byN;
    for (const auto& r : rows) {
        if (r.pair != "lookup") continue;
        if (r.structure == "hash_table")  byN[r.n].first  = r.collision_rate;
        if (r.structure == "cuckoo_hash") byN[r.n].second = r.collision_rate;
    }
    if (byN.empty()) return;

    std::ostringstream oss;
    oss << "$D << EOD\n# n ht_coll_ratio ck_rehashes\n";
    for (const auto& kv : byN)
        oss << kv.first << " " << kv.second.first << " " << kv.second.second << "\n";
    oss << "EOD\n";

    oss << "set terminal png size 920,540 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_colisoes.png") << "\"\n"
        << "set title \"Colisoes (hash_table) e Rehashes (cuckoo_hash)\"\n"
        << "set xlabel \"n\"\n"
        << "set ylabel \"Colisoes/n   |   Rehashes (abs)\"\n"
        << "set y2label \"Rehashes (cuckoo)\"\n"
        << "set ytics nomirror\n"
        << "set y2tics\n"
        << "set grid\n"
        << "set key outside right top\n"
        << "set style data linespoints\n"
        << "plot $D using 1:2 title \"hash_table colisoes/n\" lw 2 pt 7 lc 1 axes x1y1, \\\n"
        << "     $D using 1:3 title \"cuckoo rehashes\"       lw 2 pt 5 lc 2 axes x1y2\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_colisoes.png\n");
}

/* ============================================================
 * Ponto de entrada benchmark
 * ============================================================ */
void ChartGenerator::generateBenchmarkCharts(const std::vector<BenchmarkRow>& rows) const {
    std::printf("[chart] Gerando graficos de benchmark em '%s/'...\n", dir_.c_str());
    for (const auto& kv : PAIR_STRUCTS) {
        chartTempo(kv.first, rows);
        chartMicros(kv.first, rows);
    }
    chartMemoria(rows);
    chartColisoes(rows);
    std::printf("[chart] %zu graficos de benchmark concluidos.\n",
                PAIR_STRUCTS.size() * 2 + 2);
}

/* ============================================================
 * Restricoes
 * ============================================================ */

void ChartGenerator::chartR2(const RestrictionChartData& d) const {
    static const char* DN[6] = {
        "limpeza","manutencao","garagem","lavanderia","serv.quarto","cozinha"
    };

    std::ostringstream oss;

    /* bloco de dados: pico medio por departamento (sem teto vs com teto) */
    oss << "$DEPT << EOD\n";
    for (int i = 0; i < 6; i++) {
        oss << "\"" << DN[i] << "\" "
            << d.r2_pico_dept_sem[i] << " " << d.r2_pico_dept_com[i] << "\n";
    }
    oss << "EOD\n";

    /* bloco de dados: espera media, max-media e max-absoluta */
    oss << "$ESP << EOD\n"
        << "\"Esp.Media\" "   << d.r2_espera_media_avg << "\n"
        << "\"Max.Media\" "   << d.r2_espera_max_avg   << "\n"
        << "\"Max.Abs\" "     << d.r2_espera_max_abs   << "\n"
        << "EOD\n";

    oss << "set terminal png size 1200,520 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r2.png") << "\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.9\n"
        << "set grid ytics\n";

    oss << "set multiplot title \"R2 - Memoria: Fila de Espera Limitada"
        << " (teto=" << d.r2_limite
        << ", N=" << d.r2_n
        << ", " << d.r2_runs << " rodadas)\"\n";

    /* painel esquerdo (mais largo): pico por departamento */
    oss << "set size 0.62,1.0\n"
        << "set origin 0.0,0.0\n"
        << "set title \"Pico de fila por departamento (media de "
        << d.r2_runs << " rodadas)\"\n"
        << "set ylabel \"Tarefas na fila (heap + overflow)\"\n"
        << "set key top right font \",9\"\n"
        << "set xtics rotate by -20 font \",9\"\n"
        << "plot $DEPT using 2:xticlabels(1) title \"Sem teto\" lc rgb \"#4472C4\", \\\n"
        << "     $DEPT using 3 title \"Com teto (heap+overflow)\" lc rgb \"#ED7D31\"\n";

    /* painel direito: tempo de espera no overflow */
    oss << "set size 0.38,1.0\n"
        << "set origin 0.62,0.0\n"
        << "set title \"Tempo em fila de overflow (s simulados)\"\n"
        << "set ylabel \"Segundos simulados\"\n"
        << "set key off\n"
        << "set xtics rotate by -15 font \",9\"\n"
        << "set style histogram clustered gap 2\n"
        << "plot $ESP using 2:xticlabels(1) notitle lc rgb \"#70AD47\"\n";

    oss << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r2.png\n");
}

void ChartGenerator::chartR9(const RestrictionChartData& d) const {
    /* yrange com zoom para o painel de dias simulados */
    double ymin_days = std::min(d.r9_finalday_base_avg, d.r9_finalday_ampl_avg) * 0.997;
    double ymax_days = std::max(d.r9_finalday_base_avg, d.r9_finalday_ampl_avg) * 1.003;
    /* garante pelo menos 1% de margem visual se os valores forem identicos */
    if (ymax_days - ymin_days < 0.01) { ymin_days -= 0.05; ymax_days += 0.05; }

    std::ostringstream oss;

    /* dados compartilhados pelos 4 paineis */
    oss << "$TASKS << EOD\n"
        << "\"Baseline\"    " << d.r9_tarefas_base << "\n"
        << "\"Amplificado\" " << d.r9_tarefas_ampl << "\n"
        << "EOD\n"
        << "$PICO << EOD\n"
        << "\"Baseline\"    " << d.r9_pico_base << "\n"
        << "\"Amplificado\" " << d.r9_pico_ampl << "\n"
        << "EOD\n"
        << "$DIAS << EOD\n"
        << "\"Baseline\"    " << d.r9_finalday_base_avg << "\n"
        << "\"Amplificado\" " << d.r9_finalday_ampl_avg << "\n"
        << "EOD\n"
        << "$WALL << EOD\n"
        << "\"Baseline\"    " << d.r9_wallclock_base_ms << "\n"
        << "\"Amplificado\" " << d.r9_wallclock_ampl_ms << "\n"
        << "EOD\n";

    oss << "set terminal png size 1100,640 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r9.png") << "\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.7\n"
        << "set grid ytics\n"
        << "set key off\n";

    oss << "set multiplot layout 2,2"
        << " title \"R9 - Processamento: Carga de Pico x" << d.r9_mult
        << " (" << d.r9_runs << " rodadas, medias)\"\n";

    /* painel 1 (top-left): total de tarefas */
    oss << "set title \"Tarefas completadas (total c/ filhas)\"\n"
        << "set ylabel \"Tarefas\"\n"
        << "set yrange [*:*]\n"
        << "set xtics rotate by 0 font \",9\"\n"
        << "plot $TASKS using 2:xticlabels(1) notitle lc rgb \"#4472C4\"\n";

    /* painel 2 (top-right): pico de fila */
    oss << "set title \"Pico de fila pendente\"\n"
        << "set ylabel \"Tarefas pendentes\"\n"
        << "set yrange [*:*]\n"
        << "plot $PICO using 2:xticlabels(1) notitle lc rgb \"#ED7D31\"\n";

    /* painel 3 (bottom-left): tempo simulado de conclusao — zoom na diferenca */
    oss << "set title \"Tempo simulado de conclusao (dias)\"\n"
        << "set ylabel \"Dias simulados\"\n"
        << "set yrange [" << ymin_days << ":" << ymax_days << "]\n"
        << "plot $DIAS using 2:xticlabels(1) notitle lc rgb \"#70AD47\"\n";

    /* painel 4 (bottom-right): wall-clock real da simulacao */
    oss << "set title \"Wall-clock da simulacao (ms reais)\"\n"
        << "set ylabel \"Milissegundos\"\n"
        << "set yrange [0:*]\n"
        << "plot $WALL using 2:xticlabels(1) notitle lc rgb \"#FFC000\"\n";

    oss << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r9.png\n");
}

void ChartGenerator::chartR12(const RestrictionChartData& d) const {
    double fator = (d.r12_wall_sem_avg > 0) ? d.r12_wall_com_avg / d.r12_wall_sem_avg : 1.0;

    std::ostringstream oss;

    /* bloco 1: wall-clock sem vs com latencia */
    oss << "$WALL << EOD\n"
        << "\"Sem latencia\" " << d.r12_wall_sem_avg  << "\n"
        << "\"Com latencia\" " << d.r12_wall_com_avg  << "\n"
        << "EOD\n";

    /* bloco 2: overhead medido vs esperado */
    oss << "$OVER << EOD\n"
        << "\"Medido\"   " << d.r12_overhead_avg  << "\n"
        << "\"Esperado\" " << d.r12_expected_avg  << "\n"
        << "EOD\n";

    oss << "set terminal png size 1000,500 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r12.png") << "\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.7\n"
        << "set grid ytics\n"
        << "set key off\n";

    oss << "set multiplot layout 1,2"
        << " title \"R12 - Latencia de Persistencia Pos-Conclusao"
        << " (" << d.r12_lat_ms << " ms/conclusao, N=" << d.r12_n
        << ", " << d.r12_runs << " rodadas)\"\n";

    /* painel esquerdo: wall-clock total (sem vs com) — escala log p/ mostrar diferenca */
    oss << "set title \"Wall-clock total (media de " << d.r12_runs << " rodadas)\"\n"
        << "set ylabel \"Milissegundos (escala log)\"\n"
        << "set logscale y\n"
        << "set xtics rotate by 0 font \",9\"\n"
        << "set label 1 sprintf(\"x%.0f\", " << fator << ".0)"
        << " at 0.5," << (d.r12_wall_com_avg * 0.5)
        << " center font \",11\" tc rgb \"#C00000\"\n"
        << "plot $WALL using 2:xticlabels(1) notitle lc rgb \"#4472C4\"\n"
        << "unset label 1\n";

    /* painel direito: overhead medido vs esperado (escala linear) */
    oss << "set title \"Overhead: medido vs esperado (N x " << d.r12_lat_ms << " ms)\"\n"
        << "set ylabel \"Milissegundos\"\n"
        << "unset logscale y\n"
        << "set yrange [0:*]\n"
        << "plot $OVER using 2:xticlabels(1) notitle lc rgb \"#ED7D31\"\n";

    oss << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r12.png\n");
}

void ChartGenerator::chartR18(const RestrictionChartData& d) const {
    std::ostringstream oss;
    oss << "$D1 << EOD\n"
        << "0 " << d.r18_det_discard << "\n"
        << "1 " << d.r18_det_quarantine << "\n"
        << "2 " << d.r18_det_correct << "\n"
        << "EOD\n"
        << "$D2 << EOD\n"
        << "0 " << d.r18_corrompidas << "\n"
        << "1 " << d.r18_det_correct << "\n"
        << "2 " << d.r18_falsos_pos << "\n"
        << "3 " << d.r18_perdidas << "\n"
        << "EOD\n"
        << "set terminal png size 880,520 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r18.png") << "\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.6\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set multiplot layout 1,2 title \"R18 - Dados: Corrupcao e Tratamento (N="
        << d.r18_total << ", corrompidas=" << d.r18_corrompidas << ")\"\n"

        << "set title \"Detectadas por estrategia\"\n"
        << "set ylabel \"Tarefas\"\n"
        << "set xrange [-0.5:2.5]\n"
        << "set xtics (\"DISCARD\" 0, \"QUARANTINE\" 1, \"CORRECT\" 2)\n"
        << "plot $D1 using 1:2 with boxes notitle lc rgb \"#4472C4\"\n"

        << "set title \"Qualidade da deteccao\"\n"
        << "set ylabel \"Tarefas\"\n"
        << "set xrange [-0.5:3.5]\n"
        << "set xtics (\"Corrompidas\" 0, \"Detectadas\" 1, \"Falsos+\" 2, \"Perdidas\" 3)\n"
        << "plot $D2 using 1:2 with boxes notitle lc rgb \"#ED7D31\"\n"
        << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r18.png\n");
}

void ChartGenerator::chartR21(const RestrictionChartData& d) const {
    double ratio_sl  = (d.r21_avl_ms > 0) ? d.r21_skip_ms   / d.r21_avl_ms : 0.0;
    double ratio_lin = (d.r21_avl_ms > 0) ? d.r21_linear_ms / d.r21_avl_ms : 0.0;
    std::ostringstream oss;
    oss << "set terminal png size 760,480 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r21.png") << "\"\n"
        << "set title \"R21 - Algoritmica: AVL vs Skip List vs Linear ("
        << d.r21_n << " itens, " << d.r21_q << " consultas)\"\n"
        << "set ylabel \"Tempo total (ms)\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.6\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set xtics (\"AVL O(log n)\" 0, \"SkipList O(log n)\" 1, \"Linear O(n)\" 2)\n"
        << "set xrange [-0.5:2.5]\n"
        << "set label 1 sprintf(\"x%.1f\", " << ratio_sl  << ") at 1.0,"
        << (d.r21_skip_ms   * 1.05) << " center font \",11\"\n"
        << "set label 2 sprintf(\"x%.1f\", " << ratio_lin << ") at 2.0,"
        << (d.r21_linear_ms * 1.05) << " center font \",11\"\n"
        << "plot '-' using 1:2 with boxes notitle lc rgb \"#4472C4\"\n"
        << "0 " << d.r21_avl_ms    << "\n"
        << "1 " << d.r21_skip_ms   << "\n"
        << "2 " << d.r21_linear_ms << "\n"
        << "e\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r21.png\n");
}

void ChartGenerator::generateRestrictionCharts(const RestrictionChartData& d) const {
    std::printf("[chart] Gerando graficos de restricao em '%s/'...\n", dir_.c_str());
    chartR2(d);
    chartR9(d);
    chartR12(d);
    chartR18(d);
    chartR21(d);
    std::printf("[chart] 5 graficos de restricao concluidos.\n");
}
