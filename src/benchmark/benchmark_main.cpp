/* =============================================================
 *  benchmark_main.cpp - executavel dedicado ao benchmark.
 *
 *  Uso:
 *    ./benchmark.exe                            (tamanhos padrao)
 *    ./benchmark.exe data/saida.csv             (CSV customizado)
 *    ./benchmark.exe data/saida.csv 2000        (consultas por medicao)
 *    ./benchmark.exe data/saida.csv 2000 5      (rodadas para media)
 * ============================================================= */

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

#include "benchmark_runner.hpp"
#include "chart_generator.hpp"

/* Agrupa linhas de 'rows' por par e por n.
 * Retorna um map: pair -> map: n -> vector<BenchmarkRow>. */
static std::map<std::string, std::map<int, std::vector<BenchmarkRow>>>
agrupar(const std::vector<BenchmarkRow>& rows) {
    std::map<std::string, std::map<int, std::vector<BenchmarkRow>>> g;
    for (const auto& r : rows) g[r.pair][r.n].push_back(r);
    return g;
}

/* Procura uma row pelo nome da estrutura num vetor. */
static const BenchmarkRow* buscar(const std::vector<BenchmarkRow>& v,
                                  const std::string& s) {
    for (const auto& r : v) if (r.structure == s) return &r;
    return nullptr;
}

/* Imprime linha de separacao. */
static void sep(char c = '-', int w = 72) {
    for (int i = 0; i < w; i++) std::putchar(c);
    std::putchar('\n');
}

int main(int argc, char** argv) {
    std::string csvPath = (argc > 1) ? argv[1] : "data/benchmark_results.csv";
    int queries = (argc > 2) ? std::atoi(argv[2]) : 2000;
    int runs    = (argc > 3) ? std::atoi(argv[3]) : 5;
    if (queries < 1) queries = 2000;
    if (runs    < 1) runs    = 5;

    std::vector<int> sizes = {1000, 2000, 4000, 8000, 16000};

    sep('=');
    std::printf("  BENCHMARK DAS ESTRUTURAS DE DADOS\n");
    sep('=');
    std::printf("  Pares comparados:\n");
    std::printf("    lookup       : hash_table   vs cuckoo_hash      (busca O(1))\n");
    std::printf("    range        : avl_tree vs skip_list vs linear   (faixa O(log n) vs O(n))\n");
    std::printf("    connectivity : union_find   vs naive_components  (conectividade)\n");
    std::printf("    nearest      : kdtree       vs bruteforce_nn     (vizinho proximo)\n");
    std::printf("  Tamanhos      : ");
    for (int s : sizes) std::printf("%d ", s);
    std::printf("\n  Consultas/par : %d\n  Rodadas/n     : %d (medias dos tempos)\n", queries, runs);
    sep('=');

    BenchmarkRunner runner(/*seed=*/2026);
    std::vector<BenchmarkRow> rows = runner.run(sizes, queries, runs);

    if (!runner.writeCsv(csvPath, rows)) {
        std::printf("\nERRO: nao consegui escrever CSV em '%s'.\n", csvPath.c_str());
        return 1;
    }

    /* ============================================================
     * RESUMO FINAL — organizado por par comparavel
     * ============================================================ */
    auto g = agrupar(rows);
    std::printf("\n");
    sep('=');
    std::printf("  RESUMO FINAL (medias de %d rodadas por n)\n", runs);
    sep('=');

    /* --- 1. LOOKUP: hash_table vs cuckoo_hash --- */
    std::printf("\n[LOOKUP] hash_table vs cuckoo_hash — busca por id (O(1) esperado)\n");
    sep();
    std::printf("%-7s  %-14s  %10s  %10s  %10s  %9s  %9s  %s\n",
                "n", "estrutura", "insert(ms)", "remove(ms)", "query(ms)", "us/op", "mem(KB)", "col/item");
    sep();
    for (int sz : sizes) {
        auto& v = g["lookup"][sz];
        for (const char* s : {"hash_table", "cuckoo_hash"}) {
            const auto* r = buscar(v, s);
            if (!r) continue;
            std::printf("%-7d  %-14s  %10.3f  %10.3f  %10.3f  %9.4f  %9.1f  %.3f\n",
                        r->n, r->structure.c_str(),
                        r->insert_ms, r->remove_ms, r->query_ms,
                        r->query_us_op, r->memory_kb, r->collision_rate);
        }
        /* linha de ganho */
        const auto* ht = buscar(v, "hash_table");
        const auto* ck = buscar(v, "cuckoo_hash");
        if (ht && ck && ck->query_us_op > 0) {
            double g_ck = ht->query_us_op / ck->query_us_op;
            if (g_ck >= 1.0)
                std::printf("%-7d  >> cuckoo_hash %.2fx mais rapido na consulta\n", sz, g_ck);
            else
                std::printf("%-7d  >> hash_table %.2fx mais rapido na consulta\n", sz, 1.0/g_ck);
        }
    }
    sep();
    std::printf("  hash_table  usa encadeamento (chaining) — O(1) amortizado, menos memoria de controle.\n");
    std::printf("  cuckoo_hash usa duas tabelas sem chain — O(1) worst-case para lookup, mais kicks\n");
    std::printf("  (expulsoes) no insert quando a carga e alta.\n");

    /* --- 2. RANGE: avl_tree vs skip_list vs linear_index --- */
    std::printf("\n[RANGE] avl_tree vs skip_list vs linear_index — consulta por faixa de prioridade\n");
    sep();
    std::printf("%-7s  %-14s  %10s  %10s  %10s  %9s  %9s\n",
                "n", "estrutura", "insert(ms)", "remove(ms)", "query(ms)", "us/op", "mem(KB)");
    sep();
    for (int sz : sizes) {
        auto& v = g["range"][sz];
        for (const char* s : {"avl_tree", "skip_list", "linear_index"}) {
            const auto* r = buscar(v, s);
            if (!r) continue;
            std::printf("%-7d  %-14s  %10.3f  %10.3f  %10.3f  %9.4f  %9.1f\n",
                        r->n, r->structure.c_str(),
                        r->insert_ms, r->remove_ms, r->query_ms,
                        r->query_us_op, r->memory_kb);
        }
        const auto* avl = buscar(v, "avl_tree");
        const auto* sl  = buscar(v, "skip_list");
        const auto* lin = buscar(v, "linear_index");
        if (avl && sl && lin && avl->query_us_op > 0 && sl->query_us_op > 0) {
            double g_avl_lin = (avl->query_us_op > 0) ? lin->query_us_op / avl->query_us_op : 0.0;
            double g_sl_lin  = (sl->query_us_op  > 0) ? lin->query_us_op / sl->query_us_op  : 0.0;
            double g_avl_sl  = avl->query_us_op / sl->query_us_op;
            std::printf("%-7d  >> avl %.2fx e skip %.2fx mais rapidos que linear", sz, g_avl_lin, g_sl_lin);
            if (g_avl_sl >= 1.0) std::printf("; avl %.2fx mais rapido que skip\n", g_avl_sl);
            else                  std::printf("; skip %.2fx mais rapido que avl\n", 1.0/g_avl_sl);
        }
    }
    sep();
    std::printf("  avl_tree    arvore balanceada — O(log n) para encontrar inicio da faixa, depois O(k).\n");
    std::printf("  skip_list   lista probabilistica — O(log n) esperado, mesma complexidade que AVL.\n");
    std::printf("  linear_index varredura total do array — O(n) independente do numero de resultados.\n");

    /* --- 3. CONNECTIVITY: union_find vs naive_components --- */
    std::printf("\n[CONNECTIVITY] union_find vs naive_components — deteccao de componentes conexos\n");
    sep();
    std::printf("%-7s  %-20s  %10s  %10s  %9s  %9s\n",
                "n", "estrutura", "insert(ms)", "query(ms)", "us/op", "mem(KB)");
    sep();
    for (int sz : sizes) {
        auto& v = g["connectivity"][sz];
        for (const char* s : {"union_find", "naive_components"}) {
            const auto* r = buscar(v, s);
            if (!r) continue;
            std::printf("%-7d  %-20s  %10.3f  %10.3f  %9.4f  %9.1f\n",
                        r->n, r->structure.c_str(),
                        r->insert_ms, r->query_ms,
                        r->query_us_op, r->memory_kb);
        }
        const auto* uf = buscar(v, "union_find");
        const auto* nc = buscar(v, "naive_components");
        if (uf && nc && uf->query_us_op > 0)
            std::printf("%-7d  >> union_find %.1fx mais rapido na consulta\n",
                        sz, nc->query_us_op / uf->query_us_op);
    }
    sep();
    std::printf("  union_find      path compression + union by rank — O(alfa(n)) ≈ O(1) por operacao.\n");
    std::printf("  naive_components BFS completo a cada consulta — O(n+m) por query.\n");

    /* --- 4. NEAREST: kdtree vs bruteforce_nn --- */
    std::printf("\n[NEAREST] kdtree vs bruteforce_nn — vizinho mais proximo em 2D\n");
    sep();
    std::printf("%-7s  %-14s  %10s  %10s  %9s  %9s\n",
                "n", "estrutura", "insert(ms)", "query(ms)", "us/op", "mem(KB)");
    sep();
    for (int sz : sizes) {
        auto& v = g["nearest"][sz];
        for (const char* s : {"kdtree", "bruteforce_nn"}) {
            const auto* r = buscar(v, s);
            if (!r) continue;
            std::printf("%-7d  %-14s  %10.3f  %10.3f  %9.4f  %9.1f\n",
                        r->n, r->structure.c_str(),
                        r->insert_ms, r->query_ms,
                        r->query_us_op, r->memory_kb);
        }
        const auto* kd = buscar(v, "kdtree");
        const auto* bf = buscar(v, "bruteforce_nn");
        if (kd && bf && kd->query_us_op > 0)
            std::printf("%-7d  >> kdtree %.2fx mais rapido na consulta\n",
                        sz, bf->query_us_op / kd->query_us_op);
    }
    sep();
    std::printf("  kdtree       particionamento espacial — O(sqrt n) esperado por consulta.\n");
    std::printf("  bruteforce_nn calcula distancia para TODOS os pontos — O(n) por consulta.\n");

    sep('=');
    std::printf("  CSV gravado em: %s  (%zu linhas)\n", csvPath.c_str(), rows.size());
    std::printf("  Graficos em: charts/\n");
    sep('=');

    ChartGenerator cg("charts");
    cg.generateBenchmarkCharts(rows);

    return 0;
}
