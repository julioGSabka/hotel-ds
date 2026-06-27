#include "data_generator.hpp"

#include <string>
#include <cmath>

DataGenerator::DataGenerator(const ConfigLoader& cfg, unsigned seed)
    : rng_(seed) {
    total_tasks_       = cfg.getInt("dataset.total_tasks", 18000);
    simulated_days_    = cfg.getInt("dataset.simulated_days", 30);
    inject_corruption_ = cfg.getBool("dataset.inject_corruption", false);
    corruption_rate_   = cfg.getDouble("dataset.corruption_rate", 0.10);

    if (total_tasks_ < 1) total_tasks_ = 1;
    if (simulated_days_ < 1) simulated_days_ = 1;
    total_seconds_ = (double)simulated_days_ * 24.0 * 3600.0;

    for (int d = 0; d < DEPT_COUNT; d++) {
        std::string chave = std::string("employees.") + department_name((Department)d);
        employees_[d] = cfg.getInt(chave, 1);
        if (employees_[d] < 1) employees_[d] = 1;
    }
}

std::vector<Task*> DataGenerator::generate() {
    std::vector<Task*> tasks;
    tasks.reserve((size_t)total_tasks_);

    /* --- CHEGADAS: processo de Poisson ---
     * Taxa media lambda = total_tasks / total_seconds (tarefas por segundo).
     * Tempos entre chegadas ~ Exponencial(lambda). Acumulamos para obter
     * os instantes created_at, ja crescentes (logo, dataset ordenado). */
    double lambda = (double)total_tasks_ / total_seconds_;
    std::exponential_distribution<double> interArrival(lambda);

    /* --- DEPARTAMENTO: categorica ponderada por funcionarios --- */
    std::vector<double> pesosDept(employees_, employees_ + DEPT_COUNT);
    std::discrete_distribution<int> deptDist(pesosDept.begin(), pesosDept.end());

    /* --- PRIORIDADE 1..5: mais massa no meio --- */
    std::discrete_distribution<int> prioDist({10, 20, 40, 20, 10});

    /* --- TEMPO DE EXECUCAO: Uniforme[60, 480] segundos (1 a 8 minutos).
     * Simples de justificar: qualquer tarefa hoteleira dura entre 30 min
     * (servico rapido) e 1 hr (limpeza profunda), distribuicao plana. --- */
    std::uniform_int_distribution<int> execDist(1800, 7200);

    /* --- CORRUPCAO: Bernoulli(corruption_rate) --- */
    std::bernoulli_distribution corruptDist(
        inject_corruption_ ? corruption_rate_ : 0.0);

    double t = 0.0;
    for (int i = 0; i < total_tasks_; i++) {
        t += interArrival(rng_);

        Department dept = (Department)deptDist(rng_);
        int priority = prioDist(rng_) + 1;          /* desloca p/ faixa 1..5 */
        int exec = execDist(rng_);                    /* ja em [60,480], nunca zero */

        Task* tk = task_create(i, dept, priority, exec, t);

        /* Injecao de dados ruins (restricao R18). Marcamos a flag e
         * estragamos algum campo, para o futuro modulo de tratamento de
         * dados ter o que detectar/corrigir. */
        if (corruptDist(rng_)) {
            tk->corrupted = 1;
            tk->priority = 0;        /* prioridade invalida (fora de 1..5) */
            tk->exec_time_sec = -1;  /* duracao impossivel */
        }

        tasks.push_back(tk);
    }

    return tasks;
}
