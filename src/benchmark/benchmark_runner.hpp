#ifndef HOTEL_BENCHMARK_RUNNER_HPP
#define HOTEL_BENCHMARK_RUNNER_HPP

#include <vector>
#include <string>
#include <random>

extern "C" {
#include "../core/common.h"
#include "../core/task.h"
}

/* =============================================================
 *  benchmark_runner.hpp - harness de medicao dos pares comparaveis.
 *
 *  Mede, para tamanhos de entrada crescentes, o tempo de construcao e
 *  o tempo de consulta de cada estrutura "avancada" CONTRA o seu
 *  baseline ingenuo. Comparar so pares de MESMA finalidade e o que o
 *  enunciado exige (Secao 6); comparar estruturas de propositos
 *  diferentes anularia a pontuacao.
 *
 *  Os 5 pares medidos:
 *    lookup       : hash_table   vs cuckoo_hash      (busca por id)
 *    range        : avl_tree     vs linear_index     (consulta por faixa)
 *    connectivity : union_find   vs naive_components (conectividade)
 *    nearest      : kdtree       vs bruteforce_nn    (vizinho proximo)
 *    findmax      : heap         vs varredura linear (extrair maximo)
 *
 *  Saida: uma linha por (par, estrutura, n), exportavel em CSV para
 *  gerar as curvas de escalabilidade (tempo vs n).
 * ============================================================= */

struct BenchmarkRow {
    std::string pair;         /* finalidade comum (lookup, range, ...) */
    std::string structure;    /* qual implementacao */
    std::string role;         /* "avancada" ou "ingenua" */
    int         n;            /* tamanho da entrada */
    long        ops;          /* nº de operacoes de consulta medidas */
    double      insert_ms;    /* tempo de insercao dos n itens */
    double      remove_ms;    /* tempo de remocao dos n itens (0 se n/a) */
    double      query_ms;     /* tempo total das 'ops' consultas */
    double      query_us_op;  /* tempo medio por consulta (microssegundos) */
    double      memory_kb;    /* estimativa de uso de memoria (KB) */
    double      collision_rate; /* colisoes/n (hash_table) ou rehashes (cuckoo); 0 p/ demais */
};

class BenchmarkRunner {
public:
    explicit BenchmarkRunner(unsigned seed = 2026);

    /* Roda todos os pares para cada tamanho em 'sizes', com
     * 'queriesPerSize' consultas por medicao. */
    std::vector<BenchmarkRow> run(const std::vector<int>& sizes,
                                  int queriesPerSize);

    /* Grava as linhas em CSV (sobrescreve). Retorna false se falhar. */
    bool writeCsv(const std::string& path,
                  const std::vector<BenchmarkRow>& rows) const;

private:
    /* Cria um pool de n tarefas sinteticas (dono temporario; liberadas
     * ao fim de cada tamanho). */
    std::vector<Task*> makePool(int n);

    void benchLookup(int n, int q, std::vector<BenchmarkRow>& out,
                     const std::vector<Task*>& pool);
    void benchRange(int n, int q, std::vector<BenchmarkRow>& out,
                    const std::vector<Task*>& pool);
    void benchConnectivity(int n, int q, std::vector<BenchmarkRow>& out);
    void benchNearest(int n, int q, std::vector<BenchmarkRow>& out,
                      const std::vector<Task*>& pool);
    void benchFindMax(int n, std::vector<BenchmarkRow>& out,
                      const std::vector<Task*>& pool);

    std::mt19937 rng_;
};

#endif /* HOTEL_BENCHMARK_RUNNER_HPP */
