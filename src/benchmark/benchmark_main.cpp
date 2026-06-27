/* =============================================================
 *  benchmark_main.cpp - executavel dedicado ao benchmark.
 *
 *  Separado da simulacao (hotel_sim) de proposito: a simulacao valida
 *  o comportamento do sistema; o benchmark mede desempenho das
 *  estruturas de forma isolada e reproduzivel. Cada par comparavel e
 *  medido em tamanhos crescentes e o resultado vai para um CSV, base
 *  das curvas de escalabilidade exigidas pelo enunciado.
 *
 *  Uso:
 *    ./benchmark.exe                       (tamanhos padrao, CSV padrao)
 *    ./benchmark.exe data/saida.csv        (escolhe o caminho do CSV)
 *    ./benchmark.exe data/saida.csv 2000   (escolhe tambem o nº de consultas)
 * ============================================================= */

#include <cstdio>
#include <string>
#include <vector>

#include "benchmark_runner.hpp"
#include "chart_generator.hpp"

int main(int argc, char** argv) {
    std::string csvPath = (argc > 1) ? argv[1] : "data/benchmark_results.csv";
    int queries = (argc > 2) ? std::atoi(argv[2]) : 2000;
    if (queries < 1) queries = 2000;

    /* Tamanhos crescentes (escala ~ x2) para enxergar a curva tempo vs n. */
    std::vector<int> sizes = {1000, 2000, 4000, 8000, 16000};

    std::printf("=== Benchmark dos pares comparaveis ===\n");
    std::printf("Consultas por medicao: %d\n", queries);
    std::printf("Tamanhos: ");
    for (int s : sizes) std::printf("%d ", s);
    std::printf("\n\n");

    BenchmarkRunner runner(/*seed=*/2026);
    std::vector<BenchmarkRow> rows = runner.run(sizes, queries);

    if (!runner.writeCsv(csvPath, rows)) {
        std::printf("\nERRO: nao consegui escrever o CSV em '%s'.\n", csvPath.c_str());
        std::printf("Crie a pasta de destino (ex.: mkdir data) e tente de novo.\n");
        return 1;
    }
    std::printf("\nCSV gravado em: %s (%zu linhas)\n", csvPath.c_str(), rows.size());

    /* Resumo no console: para cada par e tamanho, a razao ingenua/avancada
     * no tempo de consulta - o "ganho" da estrutura avancada. */
    std::printf("\n--- Tempo medio por consulta (us/op) ---\n");
    std::printf("%-13s %7s %14s %14s\n", "par", "n", "avancada", "ingenua");
    for (size_t i = 0; i + 1 < rows.size(); i++) {
        /* as linhas saem em pares (avancada, ingenua) para lookup/range/
         * connectivity/nearest/findmax; lookup tem duas "avancadas"
         * (hash e cuckoo), entao tratamos pelo campo role. */
        const BenchmarkRow& a = rows[i];
        const BenchmarkRow& b = rows[i + 1];
        if (a.pair == b.pair && a.n == b.n &&
            a.role == "avancada" && b.role == "ingenua") {
            double ganho = (a.query_us_op > 0) ? b.query_us_op / a.query_us_op : 0.0;
            std::printf("%-13s %7d %10.4f (%s) %10.4f (%s)  ganho x%.1f\n",
                        a.pair.c_str(), a.n,
                        a.query_us_op, a.structure.c_str(),
                        b.query_us_op, b.structure.c_str(), ganho);
        }
    }

    ChartGenerator cg("charts");
    cg.generateBenchmarkCharts(rows);

    std::printf("\nBenchmark concluido. Graficos em: charts/\n");
    return 0;
}
