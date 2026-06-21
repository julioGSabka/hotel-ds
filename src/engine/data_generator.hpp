#ifndef HOTEL_DATA_GENERATOR_HPP
#define HOTEL_DATA_GENERATOR_HPP

#include <vector>
#include <random>
#include "config_loader.hpp"

extern "C" {
#include "../core/common.h"
#include "../core/task.h"
}

/* =============================================================
 *  data_generator.hpp - gerador de dataset sintetico.
 *
 *  Justificativa de dataset sintetico (exigida pelo enunciado): um
 *  hotel real nao fornece um fluxo publico de tarefas com a granularidade
 *  que o trabalho pede, entao geramos um fluxo plausivel a partir de
 *  distribuicoes estatisticas classicas de teoria de filas:
 *
 *   - CHEGADAS: processo de Poisson (tempos entre chegadas ~ Exponencial).
 *     E o modelo padrao para "eventos que chegam de forma independente a
 *     uma taxa media constante", como pedidos de servico num hotel.
 *   - DEPARTAMENTO: distribuicao categorica ponderada pelo numero de
 *     funcionarios (departamentos maiores recebem mais tarefas).
 *   - PRIORIDADE (1..5): categorica com mais massa no meio.
 *   - TEMPO DE EXECUCAO: distribuicao Gamma (positiva, assimetrica a
 *     direita) - boa para duracoes de servico.
 *
 *  As Task* geradas NAO sao liberadas aqui: a posse passa para o
 *  AssignmentEngine quando ele as adota via submitTask (ver Secao 12).
 * ============================================================= */

class DataGenerator {
public:
    DataGenerator(const ConfigLoader& cfg, unsigned seed = 42);

    /* Gera o dataset completo. As tarefas saem ORDENADAS por created_at
     * (consequencia natural do processo de chegada), com ids sequenciais
     * a partir de 0. */
    std::vector<Task*> generate();

    int totalTasks() const { return total_tasks_; }
    double totalSeconds() const { return total_seconds_; }

private:
    int    total_tasks_;
    int    simulated_days_;
    double total_seconds_;
    bool   inject_corruption_;
    double corruption_rate_;

    int    employees_[DEPT_COUNT]; /* peso categorico = nº de funcionarios */

    std::mt19937 rng_;
};

#endif /* HOTEL_DATA_GENERATOR_HPP */
