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
#include <iomanip>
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
};

/* Complexidade teorica por estrutura (mesmo indice que PAIR_STRUCTS).
 * 1=O(1), 2=O(log n), 3=O(n), 6=O(sqrt n). */
static const std::map<std::string, std::vector<int>> COMPLEXITY = {
    {"lookup",       {1, 1}},
    {"range",        {2, 2, 3}},
    {"connectivity", {1, 3}},
    {"nearest",      {6, 3}},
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
 * Benchmark chart 1 por par: tempo (ms vs n)
 *
 * lookup/range : plota insert + query + remove
 *   - Cor codifica a OPERACAO (mesma em todos os pares):
 *       insert = azul (#4472C4), query = vermelho (#C00000), remove = verde (#4EAA25)
 *   - Estilo de linha codifica a ESTRUTURA:
 *       struct 0: solid (dt 1) + circulo (pt 7)
 *       struct 1: tracejado (dt 4) + triangulo (pt 9)
 *       struct 2: pontilhado (dt 3) + quadrado (pt 5)
 *
 * connectivity/nearest : plota SOMENTE query
 *   - Cada estrutura tem uma cor propria (foco e a comparacao entre estruturas)
 * ============================================================ */
void ChartGenerator::chartTempo(const std::string& pair,
                                const std::vector<BenchmarkRow>& rows) const {
    auto it = PAIR_STRUCTS.find(pair);
    if (it == PAIR_STRUCTS.end()) return;
    const auto& structs = it->second;
    int S = (int)structs.size();

    auto pts = extractStructs(pair, rows);
    if (pts.empty()) return;

    /* Pares que mostram apenas query (a insercao nao e o foco da comparacao). */
    bool query_only = (pair == "connectivity" || pair == "nearest");

    /* Cores por operacao (fixas em todos os pares). */
    static const char* COL_INS = "#4472C4";  /* azul  */
    static const char* COL_QRY = "#C00000";  /* vermelho escuro */
    static const char* COL_RM  = "#4EAA25";  /* verde */

    /* Cores por estrutura (para modo query_only). */
    static const char* COL_STRUCT[] = {"#4472C4", "#C00000", "#70AD47", "#7030A0"};

    /* Estilo de linha por estrutura. */
    static const int DT_STRUCT[] = {1, 4, 3, 2};
    static const int PT_STRUCT[] = {7, 9, 5, 11};

    std::ostringstream oss;

    /* --- bloco de dados --- */
    oss << "$D << EOD\n# n";
    if (query_only) {
        for (const auto& s : structs) oss << " " << s << "_qry";
    } else {
        for (const auto& s : structs) oss << " " << s << "_ins " << s << "_qry " << s << "_rm";
    }
    oss << "\n";
    for (const auto& pt : pts) {
        oss << pt.n;
        for (int i = 0; i < S; i++) {
            const MetricPoint& m = (i < (int)pt.m.size()) ? pt.m[i] : MetricPoint{};
            if (query_only) {
                oss << " " << m.query_ms;
            } else {
                oss << " " << m.insert_ms << " " << m.query_ms << " " << m.remove_ms;
            }
        }
        oss << "\n";
    }
    oss << "EOD\n";

    /* --- titulo e descricao --- */
    std::string titulo, subtitulo;
    if (pair == "lookup") {
        titulo    = "LOOKUP: Insercao, Consulta e Remocao por ID";
        subtitulo = "hash_table (chaining) vs cuckoo_hash (deslocamento)";
    } else if (pair == "range") {
        titulo    = "RANGE: Insercao, Consulta por Faixa e Remocao";
        subtitulo = "avl_tree vs skip_list vs linear_index  |  faixa prio 3-5";
    } else if (pair == "connectivity") {
        titulo    = "CONNECTIVITY: Tempo de Consulta de Conectividade";
        subtitulo = "union_find O(alfa(n)) vs naive_components O(n+m)";
    } else {
        titulo    = "NEAREST: Tempo de Consulta Vizinho Mais Proximo";
        subtitulo = "kdtree O(sqrt n) vs bruteforce_nn O(n)";
    }

    /* --- cabecalho gnuplot --- */
    int H = query_only ? 460 : 520;
    oss << "set terminal png size 1000," << H << " enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_" + pair + "_tempo.png") << "\"\n"
        << "set title \"" << titulo << "\\n{/*0.85 " << subtitulo << "}\"\n"
        << "set xlabel \"n (tamanho do dataset)\"\n"
        << "set ylabel \"Tempo (ms)\"\n"
        << "set grid\n"
        << "set style data linespoints\n"
        << "set key outside right center font \",9\" spacing 1.4 samplen 3\n"
        << "plot ";

    if (query_only) {
        /* Uma linha por estrutura, cada uma com cor propria. */
        for (int i = 0; i < S; i++) {
            int col = 2 + i;
            if (i > 0) oss << ", \\\n     ";
            oss << "$D using 1:" << col
                << " title \"" << structs[i] << " (query)\""
                << " lw 2.5 pt " << PT_STRUCT[i % 4]
                << " lc rgb \"" << COL_STRUCT[i % 4] << "\" dt " << DT_STRUCT[i % 4];
        }
    } else {
        /* Tres linhas por estrutura: insert (azul), query (vermelho), remove (verde).
         * O estilo de linha (dt + pt) identifica a estrutura. */
        for (int i = 0; i < S; i++) {
            int col_ins = 2 + i * 3;
            int col_qry = col_ins + 1;
            int col_rm  = col_ins + 2;
            int dt = DT_STRUCT[i % 4];
            int pt = PT_STRUCT[i % 4];
            if (i > 0) oss << ", \\\n     ";
            oss << "$D using 1:" << col_ins
                << " title \"" << structs[i] << " — insert\""
                << " lw 2 pt " << pt << " lc rgb \"" << COL_INS << "\" dt " << dt
                << ", \\\n     $D using 1:" << col_qry
                << " title \"" << structs[i] << " — query\""
                << " lw 2 pt " << pt << " lc rgb \"" << COL_QRY << "\" dt " << dt
                << ", \\\n     $D using 1:" << col_rm
                << " title \"" << structs[i] << " — remove\""
                << " lw 2 pt " << pt << " lc rgb \"" << COL_RM  << "\" dt " << dt;
        }
    }
    oss << "\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_%s_tempo.png\n", pair.c_str());
}

/* ============================================================
 * Benchmark chart 2 por par: us/op + curva de referencia teorica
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
    int    minN = pts.front().n;
    int    maxN = pts.back().n;

    std::vector<double> y0(S);
    for (int i = 0; i < S; i++) {
        const MetricPoint& m = (i < (int)pts[0].m.size()) ? pts[0].m[i] : MetricPoint{};
        y0[i] = m.us > 0 ? m.us : 1.0;
    }

    /* Cores e estilos por estrutura (mesmo esquema de chartTempo query_only). */
    static const char* COL_STRUCT[] = {"#4472C4", "#C00000", "#70AD47", "#7030A0"};
    static const int   DT_STRUCT[]  = {1, 4, 3, 2};
    static const int   PT_STRUCT[]  = {7, 9, 5, 11};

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

    std::string titulo;
    if      (pair == "lookup")       titulo = "LOOKUP: us/consulta + curva teorica  (hash_table vs cuckoo_hash)";
    else if (pair == "range")        titulo = "RANGE: us/consulta + curva teorica  (avl vs skip vs linear)";
    else if (pair == "connectivity") titulo = "CONNECTIVITY: us/consulta + curva teorica  (union_find vs naive)";
    else                             titulo = "NEAREST: us/consulta + curva teorica  (kdtree vs bruteforce)";

    /* xrange ajustado ao intervalo real dos dados (evita eixo de 0 a 100000). */
    oss << "set terminal png size 1000,500 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_" + pair + "_us_op.png") << "\"\n"
        << "set title \"" << titulo << "\"\n"
        << "set xlabel \"n (tamanho do dataset)\"\n"
        << "set ylabel \"Microssegundos / operacao (us/op)\"\n"
        << "set grid\n"
        << "set logscale x 10\n"
        << "set xrange [" << (int)(minN * 0.70) << ":" << (int)(maxN * 1.45) << "]\n"
        << "set key outside right center font \",9\" spacing 1.4 samplen 3\n"
        << "set style data linespoints\n"
        << "plot ";

    for (int i = 0; i < S; i++) {
        int col_us  = 2 + i * 2;
        int col_ref = col_us + 1;
        int c  = (i < (int)comps.size()) ? comps[i] : 3;
        const std::string& s = structs[i];
        if (i > 0) oss << ", \\\n     ";
        oss << "$D using 1:" << col_us
            << " title \"" << s << " (medido)\""
            << " lw 2.5 pt " << PT_STRUCT[i % 4]
            << " lc rgb \"" << COL_STRUCT[i % 4] << "\" dt " << DT_STRUCT[i % 4]
            << ", \\\n     $D using 1:" << col_ref
            << " title \"" << s << " ref " << complexLabel(c) << "\""
            << " lw 1 dt 2 lc rgb \"" << COL_STRUCT[i % 4] << "\" pt 0";
    }
    oss << "\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_%s_us_op.png\n", pair.c_str());
}

/* ============================================================
 * Memoria: barras ordenadas por PAR de comparacao, cada par
 * com uma cor propria.
 *
 * Ordem e cores:
 *   LOOKUP      (hash_table, cuckoo_hash)   : azul     #4472C4
 *   RANGE       (avl_tree, skip_list, linear): verde    #70AD47
 *   CONNECTIVITY(union_find, naive_comp)     : laranja  #ED7D31
 *   NEAREST     (kdtree, bruteforce_nn)      : roxo     #7030A0
 * ============================================================ */
void ChartGenerator::chartMemoria(const std::vector<BenchmarkRow>& rows) const {
    if (rows.empty()) return;

    int maxN = 0;
    for (const auto& r : rows) if (r.n > maxN) maxN = r.n;

    /* Coleta memoria no maior n. */
    std::map<std::string, double> mem;
    for (const auto& r : rows)
        if (r.n == maxN) mem[r.structure] = r.memory_kb;
    if (mem.empty()) return;

    /* Ordem fixa por par de comparacao. */
    struct Entry { std::string name; const char* color; const char* pair_label; };
    static const Entry ORDER[] = {
        {"hash_table",       "#4472C4", "LOOKUP"},
        {"cuckoo_hash",      "#4472C4", "LOOKUP"},
        {"avl_tree",         "#70AD47", "RANGE"},
        {"skip_list",        "#70AD47", "RANGE"},
        {"linear_index",     "#70AD47", "RANGE"},
        {"union_find",       "#ED7D31", "CONNECTIVITY"},
        {"naive_components", "#ED7D31", "CONNECTIVITY"},
        {"kdtree",           "#7030A0", "NEAREST"},
        {"bruteforce_nn",    "#7030A0", "NEAREST"},
    };
    static const int N_ORDER = (int)(sizeof(ORDER)/sizeof(ORDER[0]));

    /* Monta lista de (nome, kb, cor) apenas para estruturas presentes. */
    std::vector<std::tuple<std::string,double,const char*>> entries;
    for (int i = 0; i < N_ORDER; i++) {
        auto it = mem.find(ORDER[i].name);
        if (it != mem.end())
            entries.emplace_back(ORDER[i].name, it->second, ORDER[i].color);
    }
    if (entries.empty()) return;

    std::ostringstream oss;

    /* Cada barra e plotada individualmente para poder ter cor propria.
     * Usamos o recurso: plot for [] $D ... — mas como as cores diferem
     * por entrada, emitimos um bloco "$Dn" por estrutura e unimos com ','. */
    for (int i = 0; i < (int)entries.size(); i++) {
        oss << "$D" << i << " << EOD\n"
            << i << " " << std::get<1>(entries[i]) << "\n"
            << "EOD\n";
    }

    oss << "set terminal png size 1020,540 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_memoria.png") << "\"\n"
        << "set title \"Uso de Memoria Estimado por Estrutura (n=" << maxN << ")\\n"
        << "{/*0.8 Cores: azul=lookup | verde=range | laranja=connectivity | roxo=nearest}\"\n"
        << "set ylabel \"Memoria estimada (KB)\"\n"
        << "set style data boxes\n"
        << "set style fill solid 0.80 border -1\n"
        << "set boxwidth 0.7\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set xtics (";
    for (int i = 0; i < (int)entries.size(); i++) {
        if (i > 0) oss << ", ";
        oss << "\"" << std::get<0>(entries[i]) << "\" " << i;
    }
    oss << ") rotate by -28 font \",9\"\n"
        << "set yrange [0:*]\n"
        << "set xrange [-0.7:" << (int)entries.size() - 1 + 0.7 << "]\n"
        << "plot ";
    for (int i = 0; i < (int)entries.size(); i++) {
        if (i > 0) oss << ", \\\n     ";
        oss << "$D" << i << " using 1:2 notitle lc rgb \"" << std::get<2>(entries[i]) << "\"";
    }
    oss << "\n";

    gnuplot(oss.str());
    std::printf("  [chart] bench_memoria.png\n");
}

/* ============================================================
 * Colisoes por item inserido — hash_table vs cuckoo_hash.
 *
 * Ambas as metricas sao agora "colisoes/item":
 *   hash_table  : colisoes_encadeamento / n
 *   cuckoo_hash : kicks (expulsoes)     / n
 * Eixo y unico, comparacao direta.
 * ============================================================ */
void ChartGenerator::chartColisoes(const std::vector<BenchmarkRow>& rows) const {
    std::map<int, std::pair<double,double>> byN;
    for (const auto& r : rows) {
        if (r.pair != "lookup") continue;
        if (r.structure == "hash_table")  byN[r.n].first  = r.collision_rate;
        if (r.structure == "cuckoo_hash") byN[r.n].second = r.collision_rate;
    }
    if (byN.empty()) return;

    int minN = byN.begin()->first;
    int maxN = byN.rbegin()->first;

    std::ostringstream oss;
    oss << "$D << EOD\n# n ht_col_per_item ck_kicks_per_item\n";
    for (const auto& kv : byN)
        oss << kv.first << " " << kv.second.first << " " << kv.second.second << "\n";
    oss << "EOD\n";

    oss << "set terminal png size 960,500 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("bench_colisoes.png") << "\"\n"
        << "set title \"Colisoes por item inserido: hash_table vs cuckoo_hash\\n"
        << "{/*0.8 hash_table: colisoes de encadeamento / n  |  cuckoo_hash: expulsoes (kicks) / n}\"\n"
        << "set xlabel \"n (tamanho do dataset)\"\n"
        << "set ylabel \"Colisoes / item\"\n"
        << "set xrange [" << (int)(minN * 0.75) << ":" << (int)(maxN * 1.30) << "]\n"
        << "set yrange [0:*]\n"
        << "set grid\n"
        << "set key outside right center font \",9\" spacing 1.5 samplen 3\n"
        << "set style data linespoints\n"
        << "plot $D using 1:2 title \"hash_table  (chaining / n)\" lw 2.5 pt 7 lc rgb \"#4472C4\", \\\n"
        << "     $D using 1:3 title \"cuckoo_hash (kicks / n)\"     lw 2.5 pt 9 lc rgb \"#ED7D31\" dt 4\n";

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

    /* Calcula yranges explicitamente — evita aviso gnuplot "empty y range"
     * quando todos os valores de um painel forem identicos. */
    double dept_max = 0.0;
    for (int i = 0; i < 6; i++) {
        dept_max = std::max(dept_max, d.r2_pico_dept_sem[i]);
        dept_max = std::max(dept_max, d.r2_pico_dept_com[i]);
    }
    if (dept_max <= 0.0) dept_max = 1.0;
    double dept_top = dept_max * 1.20;

    double esp_max = std::max({d.r2_espera_media_avg, d.r2_espera_max_avg, d.r2_espera_max_abs});
    if (esp_max <= 0.0) esp_max = 1.0;
    double esp_top = esp_max * 1.20;

    std::ostringstream oss;

    oss << "$DEPT << EOD\n";
    for (int i = 0; i < 6; i++) {
        oss << "\"" << DN[i] << "\" "
            << d.r2_pico_dept_sem[i] << " " << d.r2_pico_dept_com[i] << "\n";
    }
    oss << "EOD\n";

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

    oss << "set size 0.62,1.0\n"
        << "set origin 0.0,0.0\n"
        << "set title \"Pico de fila por departamento (media de "
        << d.r2_runs << " rodadas)\"\n"
        << "set ylabel \"Tarefas na fila (heap + overflow)\"\n"
        << "set yrange [0:" << dept_top << "]\n"
        << "set key top right font \",9\"\n"
        << "set xtics rotate by -20 font \",9\"\n"
        << "plot $DEPT using 2:xticlabels(1) title \"Sem teto\" lc rgb \"#4472C4\", \\\n"
        << "     $DEPT using 3 title \"Com teto (heap+overflow)\" lc rgb \"#ED7D31\"\n";

    oss << "set size 0.38,1.0\n"
        << "set origin 0.62,0.0\n"
        << "set title \"Tempo em fila de overflow (s simulados)\"\n"
        << "set ylabel \"Segundos simulados\"\n"
        << "set yrange [0:" << esp_top << "]\n"
        << "set key off\n"
        << "set xtics rotate by -15 font \",9\"\n"
        << "set style histogram clustered gap 2\n"
        << "plot $ESP using 2:xticlabels(1) notitle lc rgb \"#70AD47\"\n";

    oss << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r2.png\n");
}

/* Calcula yrange completamente explicito a partir de dois valores para evitar
 * o aviso gnuplot "empty y range" que ele dispara ao autoscalar dados identicos.
 * Nunca usa '*'; sempre retorna [min:max] com folga de 10% acima. */
static std::string yrangeR9(double a, double b, bool from_zero = true) {
    double lo = from_zero ? 0.0 : std::min(a, b) * 0.97;
    double hi = std::max(a, b);
    if (hi <= 0.0) hi = 1.0;                   /* garante range nao-vazio */
    if (std::fabs(hi - lo) < 1e-9) hi = lo + 1.0; /* identicos: abre 1 unidade */
    hi *= 1.10;
    std::ostringstream s;
    s << "[" << lo << ":" << hi << "]";
    return s.str();
}

void ChartGenerator::chartR9(const RestrictionChartData& d) const {
    /* Todos os ranges calculados em C++ — gnuplot nao usa autoscale (*) em nenhum painel. */
    std::string yr_tasks = yrangeR9((double)d.r9_tarefas_base, (double)d.r9_tarefas_ampl);
    std::string yr_pico  = yrangeR9((double)d.r9_pico_base,    (double)d.r9_pico_ampl);
    std::string yr_wall  = yrangeR9(d.r9_wallclock_base_ms,    d.r9_wallclock_ampl_ms);

    bool dias_iguais = (std::fabs(d.r9_finalday_base_avg - d.r9_finalday_ampl_avg) < 0.01);
    std::string yr_dias  = dias_iguais
        ? yrangeR9(d.r9_finalday_base_avg, d.r9_finalday_base_avg, /*from_zero=*/true)
        : yrangeR9(d.r9_finalday_base_avg, d.r9_finalday_ampl_avg, /*from_zero=*/false);

    std::ostringstream oss;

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

    oss << "set title \"Tarefas completadas (total c/ filhas)\"\n"
        << "set ylabel \"Tarefas\"\n"
        << "set yrange " << yr_tasks << "\n"
        << "set xtics rotate by 0 font \",9\"\n"
        << "plot $TASKS using 2:xticlabels(1) notitle lc rgb \"#4472C4\"\n";

    oss << "set title \"Pico de fila pendente\"\n"
        << "set ylabel \"Tarefas pendentes\"\n"
        << "set yrange " << yr_pico << "\n"
        << "plot $PICO using 2:xticlabels(1) notitle lc rgb \"#ED7D31\"\n";

    oss << "set title \"Tempo simulado de conclusao (dias)"
        << (dias_iguais ? "" : " [zoom]") << "\"\n"
        << "set ylabel \"Dias simulados\"\n"
        << "set yrange " << yr_dias << "\n"
        << "plot $DIAS using 2:xticlabels(1) notitle lc rgb \"#70AD47\"\n";

    oss << "set title \"Wall-clock da simulacao (ms reais)\"\n"
        << "set ylabel \"Milissegundos\"\n"
        << "set yrange " << yr_wall << "\n"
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
        << "set label 1 sprintf(\"x%.0f\", " << (double)fator << ")"
        << " at 0.5," << (d.r12_wall_com_avg * 0.5)
        << " center font \",11\" tc rgb \"#C00000\"\n"
        << "plot $WALL using 2:xticlabels(1) notitle lc rgb \"#4472C4\"\n"
        << "unset label 1\n";

    /* painel direito: overhead medido vs esperado (escala linear) */
    double over_top = std::max(d.r12_overhead_avg, d.r12_expected_avg) * 1.20;
    if (over_top <= 0.0) over_top = 1.0;
    oss << "set title \"Overhead: medido vs esperado (N x " << d.r12_lat_ms << " ms)\"\n"
        << "set ylabel \"Milissegundos\"\n"
        << "unset logscale y\n"
        << "set yrange [0:" << over_top << "]\n"
        << "plot $OVER using 2:xticlabels(1) notitle lc rgb \"#ED7D31\"\n";

    oss << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r12.png\n");
}

void ChartGenerator::chartR18(const RestrictionChartData& d) const {
    /* Calcula yranges explicitamente para evitar "empty y range" quando
     * todos os valores de deteccao sao identicos (deteccao perfeita = 100%). */
    double d1_max = std::max({(double)d.r18_det_discard,
                              (double)d.r18_det_quarantine,
                              (double)d.r18_det_correct});
    if (d1_max <= 0.0) d1_max = 1.0;
    double d1_top = d1_max * 1.20;

    double d2_max = std::max({(double)d.r18_corrompidas,
                              (double)d.r18_det_correct,
                              (double)d.r18_falsos_pos,
                              (double)d.r18_perdidas});
    if (d2_max <= 0.0) d2_max = 1.0;
    double d2_top = d2_max * 1.20;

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
        << "set yrange [0:" << d1_top << "]\n"
        << "set xrange [-0.5:2.5]\n"
        << "set xtics (\"DISCARD\" 0, \"QUARANTINE\" 1, \"CORRECT\" 2)\n"
        << "plot $D1 using 1:2 with boxes notitle lc rgb \"#4472C4\"\n"

        << "set title \"Qualidade da deteccao\"\n"
        << "set ylabel \"Tarefas\"\n"
        << "set yrange [0:" << d2_top << "]\n"
        << "set xrange [-0.5:3.5]\n"
        << "set xtics (\"Corrompidas\" 0, \"Detectadas\" 1, \"Falsos+\" 2, \"Perdidas\" 3)\n"
        << "plot $D2 using 1:2 with boxes notitle lc rgb \"#ED7D31\"\n"
        << "unset multiplot\n";

    gnuplot(oss.str());
    std::printf("  [chart] rest_r18.png\n");
}

void ChartGenerator::chartR21(const RestrictionChartData& d) const {
    /* μs por consulta (media) */
    double us_avl  = (d.r21_q > 0) ? 1000.0 * d.r21_avl_ms   / d.r21_q : 0.0;
    double us_skip = (d.r21_q > 0) ? 1000.0 * d.r21_skip_ms  / d.r21_q : 0.0;
    double us_lin  = (d.r21_q > 0) ? 1000.0 * d.r21_linear_ms / d.r21_q : 0.0;

    /* CV (coeficiente de variacao) */
    double cv_avl  = (d.r21_avl_ms   > 0) ? 100.0 * d.r21_avl_ms_std  / d.r21_avl_ms   : 0.0;
    double cv_skip = (d.r21_skip_ms  > 0) ? 100.0 * d.r21_skip_ms_std / d.r21_skip_ms  : 0.0;
    double cv_lin  = (d.r21_linear_ms > 0) ? 100.0 * d.r21_lin_ms_std / d.r21_linear_ms : 0.0;

    /* errorbars: ±1σ (usando 3 colunas: x, avg, std — formato simetrico) */
    double ymax = (d.r21_linear_ms + d.r21_lin_ms_std) * 1.22;

    /* posicoes dos rotulos de ratio acima das barras (acima do topo da barra+erro) */
    double y_skip_lbl = (d.r21_skip_ms  + d.r21_skip_ms_std) + ymax * 0.04;
    double y_lin_lbl  = (d.r21_linear_ms + d.r21_lin_ms_std) + ymax * 0.04;

    /* posicoes dos rotulos µs/op dentro das barras */
    double y_avl_inner  = d.r21_avl_ms   * 0.45;
    double y_skip_inner = d.r21_skip_ms  * 0.45;
    double y_lin_inner  = d.r21_linear_ms * 0.45;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "set terminal png size 960,520 enhanced font \"Arial,10\"\n"
        << "set output \"" << p("rest_r21.png") << "\"\n"
        << "set title \"R21 - Algoritmica: AVL vs SkipList vs Linear\\n"
        << "{/*0.85 N=" << d.r21_n << " itens, Q=" << d.r21_q
        << " consultas/rodada, " << d.r21_runs << " rodadas | faixa prio 3-5}\"\n"
        << "set ylabel \"Tempo total das " << d.r21_q << " consultas (ms) — media de "
        << d.r21_runs << " rodadas\"\n"
        << "set style fill solid 0.75 border -1\n"
        << "set boxwidth 0.70\n"
        << "set grid ytics\n"
        << "set key off\n"
        << "set xrange [-0.5:2.5]\n"
        << "set yrange [0:" << ymax << "]\n"
        << "set xtics (\"AVL\\nO(log n+k)\" 0, \"SkipList\\nO(log n+k)\" 1, \"Linear\\nO(n)\" 2)\n"
        /* ratio vs AVL */
        << "set label 1 sprintf(\"x%.2f vs AVL\", " << d.r21_ratio_sl_avg
        << ") at 1.0," << y_skip_lbl << " center font \",10\"\n"
        << "set label 2 sprintf(\"x%.2f vs AVL\", " << d.r21_ratio_lin_avg
        << ") at 2.0," << y_lin_lbl  << " center font \",10\"\n"
        /* µs/op dentro de cada barra */
        << "set label 3 sprintf(\"%.1f us/q\\nCV=%.1f%%\", "
        << us_avl << "," << cv_avl  << ") at 0.0," << y_avl_inner  << " center font \",9\"\n"
        << "set label 4 sprintf(\"%.1f us/q\\nCV=%.1f%%\", "
        << us_skip << "," << cv_skip << ") at 1.0," << y_skip_inner << " center font \",9\"\n"
        << "set label 5 sprintf(\"%.1f us/q\\nCV=%.1f%%\", "
        << us_lin  << "," << cv_lin  << ") at 2.0," << y_lin_inner  << " center font \",9\"\n"
        /* nota sobre barras de erro */
        << "set label 6 \"Barras de erro: media +/- 1 sigma (" << d.r21_runs
        << " rodadas)\" at -0.45," << ymax * 0.97 << " left font \",8\"\n"
        /* 3 series separadas para colorir individualmente.
         * Formato (x, avg, sigma): boxerrorbars 3-colunas desenha barras +-sigma. */
        << "plot '-' using 1:2:3 with boxerrorbars notitle lc rgb \"#4472C4\", "
        << "     '-' using 1:2:3 with boxerrorbars notitle lc rgb \"#70AD47\", "
        << "     '-' using 1:2:3 with boxerrorbars notitle lc rgb \"#ED7D31\"\n"
        << "0 " << d.r21_avl_ms    << " " << d.r21_avl_ms_std  << "\ne\n"
        << "1 " << d.r21_skip_ms   << " " << d.r21_skip_ms_std << "\ne\n"
        << "2 " << d.r21_linear_ms << " " << d.r21_lin_ms_std  << "\ne\n";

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
