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
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

/* ---- estruturas auxiliares ---- */

struct PairPoint {
    int    n;
    double s1_insert, s1_remove, s1_query, s1_us, s1_mem, s1_coll;
    double s2_insert, s2_remove, s2_query, s2_us, s2_mem, s2_coll;
};

/* Estrutura "avancada" e "ingenua" de cada par (lookup: ambas avancadas). */
static const std::map<std::string,
                      std::pair<std::string, std::string>> PAIR_STRUCTS = {
    {"lookup",       {"hash_table",      "cuckoo_hash"}},
    {"range",        {"avl_tree",        "linear_index"}},
    {"connectivity", {"union_find",      "naive_components"}},
    {"nearest",      {"kdtree",          "bruteforce_nn"}},
    {"findmax",      {"heap",            "linear_scan"}},
};

/* Complexidade teorica (1=O(1), 2=O(log n), 3=O(n), 6=O(sqrt n)). */
static const std::map<std::string, std::pair<int,int>> COMPLEXITY = {
    {"lookup",       {1, 1}},
    {"range",        {2, 3}},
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

/* ---- extrai pontos ordenados por n para um par ---- */
static std::vector<PairPoint> extractPair(const std::string& pair,
                                          const std::vector<BenchmarkRow>& rows) {
    auto it = PAIR_STRUCTS.find(pair);
    if (it == PAIR_STRUCTS.end()) return {};
    const std::string& s1 = it->second.first;
    const std::string& s2 = it->second.second;

    std::map<int, PairPoint> byN;
    for (const auto& r : rows) {
        if (r.pair != pair) continue;
        PairPoint& pt = byN[r.n];
        pt.n = r.n;
        if (r.structure == s1) {
            pt.s1_insert = r.insert_ms;
            pt.s1_remove = r.remove_ms;
            pt.s1_query  = r.query_ms;
            pt.s1_us     = r.query_us_op;
            pt.s1_mem    = r.memory_kb;
            pt.s1_coll   = r.collision_rate;
        } else if (r.structure == s2) {
            pt.s2_insert = r.insert_ms;
            pt.s2_remove = r.remove_ms;
            pt.s2_query  = r.query_ms;
            pt.s2_us     = r.query_us_op;
            pt.s2_mem    = r.memory_kb;
            pt.s2_coll   = r.collision_rate;
        }
    }
    std::vector<PairPoint> pts;
    pts.reserve(byN.size());
    for (auto& kv : byN) pts.push_back(kv.second);
    return pts;
}

/* ============================================================
 * Benchmark chart 1 por par: insert + query + remove (ms vs n)
 * ============================================================ */
void ChartGenerator::chartTempo(const std::string& pair,
                                const std::vector<BenchmarkRow>& rows) const {
    auto pts = extractPair(pair, rows);
    if (pts.empty()) return;

    auto it = PAIR_STRUCTS.find(pair);
    const std::string& s1 = it->second.first;
    const std::string& s2 = it->second.second;

    std::ostringstream oss;
    oss << "$D << EOD\n";
    oss << "# n s1_ins s1_qry s1_rm s2_ins s2_qry s2_rm\n";
    for (const auto& pt : pts)
        oss << pt.n << " " << pt.s1_insert << " " << pt.s1_query << " " << pt.s1_remove
            << " " << pt.s2_insert << " " << pt.s2_query << " " << pt.s2_remove << "\n";
    oss << "EOD\n";

    std::string title = pair + " - Insercao, Consulta e Remocao";
    oss << "set terminal png size 920,540 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_" + pair + "_tempo.png") << "\"\n"
        << "set title \"" << title << "\"\n"
        << "set xlabel \"n (tamanho do dataset)\"\n"
        << "set ylabel \"Tempo (ms)\"\n"
        << "set grid\n"
        << "set key outside right top font \",9\"\n"
        << "set style data linespoints\n"
        << "plot $D using 1:2 title \"" << s1 << " insert\" lw 2 pt 7 lc 1, \\\n"
        << "     $D using 1:3 title \"" << s1 << " query\"  lw 2 pt 7 lc 1 dt 2, \\\n"
        << "     $D using 1:4 title \"" << s1 << " remove\" lw 2 pt 7 lc 1 dt 3, \\\n"
        << "     $D using 1:5 title \"" << s2 << " insert\" lw 2 pt 5 lc 2, \\\n"
        << "     $D using 1:6 title \"" << s2 << " query\"  lw 2 pt 5 lc 2 dt 2, \\\n"
        << "     $D using 1:7 title \"" << s2 << " remove\" lw 2 pt 5 lc 2 dt 3\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_%s_tempo.png\n", pair.c_str());
}

/* ============================================================
 * Benchmark chart 2 por par: us/op + linha de referencia teorica
 * ============================================================ */
void ChartGenerator::chartMicros(const std::string& pair,
                                 const std::vector<BenchmarkRow>& rows) const {
    auto pts = extractPair(pair, rows);
    if (pts.empty()) return;

    auto it = PAIR_STRUCTS.find(pair);
    const std::string& s1 = it->second.first;
    const std::string& s2 = it->second.second;

    auto cit = COMPLEXITY.find(pair);
    int c1 = (cit != COMPLEXITY.end()) ? cit->second.first  : 3;
    int c2 = (cit != COMPLEXITY.end()) ? cit->second.second : 3;

    /* Normaliza referencia teorica ao primeiro ponto medido. */
    double x0 = (double)pts[0].n;
    double y1_0 = pts[0].s1_us > 0 ? pts[0].s1_us : 1.0;
    double y2_0 = pts[0].s2_us > 0 ? pts[0].s2_us : 1.0;

    std::ostringstream oss;
    oss << "$D << EOD\n";
    oss << "# n s1_us s2_us s1_ref s2_ref\n";
    for (const auto& pt : pts) {
        double x = (double)pt.n;
        double r1 = refVal(x, c1, x0, y1_0);
        double r2 = refVal(x, c2, x0, y2_0);
        oss << pt.n << " " << pt.s1_us << " " << pt.s2_us
            << " " << r1 << " " << r2 << "\n";
    }
    oss << "EOD\n";

    std::string title = pair + " - Microssegundos por op + referencia teorica";
    oss << "set terminal png size 920,540 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_" + pair + "_us_op.png") << "\"\n"
        << "set title \"" << title << "\"\n"
        << "set xlabel \"n (tamanho)\"\n"
        << "set ylabel \"us / operacao\"\n"
        << "set grid\n"
        << "set logscale x 10\n"
        << "set key outside right top font \",9\"\n"
        << "set style data linespoints\n"
        << "plot $D using 1:2 title \"" << s1 << " (medido)\" lw 2 pt 7 lc 1, \\\n"
        << "     $D using 1:3 title \"" << s2 << " (medido)\" lw 2 pt 5 lc 2, \\\n"
        << "     $D using 1:4 title \"" << complexLabel(c1) << " ref " << s1 << "\" lw 1 dt 2 lc 1 pt 0, \\\n"
        << "     $D using 1:5 title \"" << complexLabel(c2) << " ref " << s2 << "\" lw 1 dt 2 lc 2 pt 0\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_%s_us_op.png\n", pair.c_str());
}

/* ============================================================
 * Memoria: todas as estruturas no maior n medido
 * ============================================================ */
void ChartGenerator::chartMemoria(const std::vector<BenchmarkRow>& rows) const {
    if (rows.empty()) return;

    /* Pega o maior n disponivel. */
    int maxN = 0;
    for (const auto& r : rows) if (r.n > maxN) maxN = r.n;

    /* Coleta uma entrada por estrutura nesse n. */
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
        << "$D << EOD\n"
        << "# estrutura memoria_kb\n";

    int idx = 0;
    std::vector<std::string> labels;
    for (const auto& kv : mem) {
        oss << "\"" << kv.first << "\" " << kv.second << "\n";
        labels.push_back(kv.first);
        idx++;
    }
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
    std::ostringstream oss;
    oss << "$D1 << EOD\n"
        << "0 " << d.r2_pico_sem_teto << "\n"
        << "1 " << d.r2_admissoes_com_teto << "\n"
        << "EOD\n"
        << "$D2 << EOD\n"
        << "0 " << d.r2_espera_media << "\n"
        << "1 " << d.r2_espera_max << "\n"
        << "EOD\n"
        << "set terminal png size 880,520 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r2.png") << "\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.6\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set multiplot layout 1,2 title \"R2 - Memoria: Fila de Espera (teto="
        << d.r2_limite << ", N=" << d.r2_n << ")\"\n"

        << "set title \"Tarefas na fila\"\n"
        << "set ylabel \"Contagem\"\n"
        << "set xrange [-0.5:1.5]\n"
        << "set xtics (\"Pico sem teto\" 0, \"Admitidas c/teto\" 1)\n"
        << "plot $D1 using 1:2 with boxes notitle lc rgb \"#4472C4\"\n"

        << "set title \"Espera por tarefa (s simulados)\"\n"
        << "set ylabel \"Segundos\"\n"
        << "set xrange [-0.5:1.5]\n"
        << "set xtics (\"Media\" 0, \"Maxima\" 1)\n"
        << "plot $D2 using 1:2 with boxes notitle lc rgb \"#ED7D31\"\n"
        << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r2.png\n");
}

void ChartGenerator::chartR9(const RestrictionChartData& d) const {
    std::ostringstream oss;
    oss << "$D1 << EOD\n"
        << "0 " << d.r9_tarefas_base << "\n"
        << "1 " << d.r9_tarefas_ampl << "\n"
        << "EOD\n"
        << "$D2 << EOD\n"
        << "0 " << d.r9_pico_base << "\n"
        << "1 " << d.r9_pico_ampl << "\n"
        << "EOD\n"
        << "set terminal png size 880,520 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r9.png") << "\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.6\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set multiplot layout 1,2 title \"R9 - Processamento: carga de pico x"
        << d.r9_mult << "\"\n"

        << "set title \"Total de tarefas\"\n"
        << "set ylabel \"Tarefas\"\n"
        << "set xrange [-0.5:1.5]\n"
        << "set xtics (\"Baseline\" 0, \"Amplificado\" 1)\n"
        << "plot $D1 using 1:2 with boxes notitle lc rgb \"#4472C4\"\n"

        << "set title \"Pico de fila pendente\"\n"
        << "set ylabel \"Tarefas pendentes\"\n"
        << "set xrange [-0.5:1.5]\n"
        << "set xtics (\"Baseline\" 0, \"Amplificado\" 1)\n"
        << "plot $D2 using 1:2 with boxes notitle lc rgb \"#ED7D31\"\n"
        << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r9.png\n");
}

void ChartGenerator::chartR12(const RestrictionChartData& d) const {
    double esperado = (double)(d.r12_lat_cfg * d.r12_n);
    std::ostringstream oss;
    oss << "set terminal png size 700,480 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r12.png") << "\"\n"
        << "set title \"R12 - Latencia de BD de Entrada ("
        << d.r12_lat_cfg << " ms/leitura, N=" << d.r12_n << ")\"\n"
        << "set ylabel \"Tempo total (ms)\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.6\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set xtics (\"Sem latencia\" 0, \"Com latencia\" 1, \"Esperado\" 2)\n"
        << "set xrange [-0.5:2.5]\n"
        << "plot '-' using 1:2 with boxes notitle lc rgb \"#4472C4\"\n"
        << "0 " << d.r12_sem_ms << "\n"
        << "1 " << d.r12_com_ms << "\n"
        << "2 " << esperado << "\n"
        << "e\n";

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
    double ratio = (d.r21_avl_ms > 0) ? d.r21_linear_ms / d.r21_avl_ms : 0.0;
    std::ostringstream oss;
    oss << "set terminal png size 700,480 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r21.png") << "\"\n"
        << "set title \"R21 - Algoritmica: AVL O(log n) vs Linear O(n) ("
        << d.r21_n << " itens, " << d.r21_q << " consultas)\"\n"
        << "set ylabel \"Tempo total (ms)\"\n"
        << "set style data histogram\n"
        << "set style histogram clustered gap 1\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.6\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set xtics (\"AVL O(log n)\" 0, \"Linear O(n)\" 1)\n"
        << "set xrange [-0.5:1.5]\n"
        << "set label 1 sprintf(\"x%.1f\", " << ratio << ") at 0.7,"
        << (d.r21_linear_ms * 0.95) << " center font \",11\"\n"
        << "plot '-' using 1:2 with boxes notitle lc rgb \"#4472C4\"\n"
        << "0 " << d.r21_avl_ms << "\n"
        << "1 " << d.r21_linear_ms << "\n"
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
