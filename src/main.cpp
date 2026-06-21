/* =============================================================
 *  main.cpp - simulacao por eventos discretos (console, sem GUI).
 *
 *  Valida o AssignmentEngine ponta a ponta: gera o dataset sintetico,
 *  faz o "replay" das chegadas em ordem cronologica, designa tarefas a
 *  funcionarios livres, agenda conclusoes e processa as tarefas-filhas
 *  geradas pela cadeia de spawn. Ao final, imprime estatisticas.
 *
 *  Modelo de tempo: simulacao por EVENTOS DISCRETOS. Em vez de avancar
 *  segundo a segundo, saltamos direto para o proximo evento relevante
 *  (uma chegada ou uma conclusao), o que torna a simulacao de 30 dias
 *  praticamente instantanea. Dois fluxos de eventos sao intercalados:
 *    - chegadas: a lista do dataset, ja ordenada por created_at;
 *    - conclusoes: uma min-heap por tempo de termino.
 * ============================================================= */

#include <cstdio>
#include <vector>
#include <queue>
#include <string>

#include "engine/config_loader.hpp"
#include "engine/data_generator.hpp"
#include "engine/assignment_engine.hpp"
#include "engine/simulation_clock.hpp"
#include "analytics/statistics.hpp"
#include "analytics/trend_forecaster.hpp"
#include "analytics/outlier_detector.hpp"

extern "C" {
#include "core/hash_table.h"
}

/* Evento de conclusao agendado: "a tarefa 'id' termina em 'time'". */
struct Evento {
    double time;
    int    id;
};
struct EventoCmp {
    /* min-heap: o evento de MENOR tempo fica no topo. */
    bool operator()(const Evento& a, const Evento& b) const {
        return a.time > b.time;
    }
};

int main(int argc, char** argv) {
    std::string cfgPath = (argc > 1) ? argv[1] : "config/hotel_config.cfg";

    /* ---------- 1) Configuracao ---------- */
    ConfigLoader cfg;
    if (!cfg.load(cfgPath)) {
        std::printf("ERRO: nao consegui abrir o config '%s'\n", cfgPath.c_str());
        std::printf("Dica: rode a partir da raiz do projeto, ou passe o caminho como argumento.\n");
        return 1;
    }
    std::printf("Config carregado de: %s\n", cfgPath.c_str());

    /* ---------- 2) Dataset sintetico ---------- */
    DataGenerator gen(cfg, /*seed=*/42);
    std::vector<Task*> chegadas = gen.generate();
    std::printf("Dataset gerado: %zu tarefas em %.0f dias simulados.\n",
                chegadas.size(), gen.totalSeconds() / 86400.0);

    /* ---------- 3) Engine ----------
     * capacidade = 3x o dataset, dando folga para as tarefas-filhas
     * (ids das filhas comecam em chegadas.size()). */
    int original = (int)chegadas.size();
    int capacidade = original * 3;
    AssignmentEngine engine(cfg, original, capacidade);
    std::printf("Engine criado com %d funcionarios, capacidade p/ %d tarefas.\n",
                engine.totalEmployees(), capacidade);

    /* ---------- 4) Loop de simulacao por eventos ---------- */
    SimulationClock clock;
    std::priority_queue<Evento, std::vector<Evento>, EventoCmp> conclusoes;

    long picoFila = 0;       /* maior fila de pendentes observada */
    long totalConclusoes = 0;

    /* Helper: designa pendentes a funcionarios livres e agenda a
     * conclusao de cada uma em 'agora + tempo_de_execucao'. Busca a
     * Task* pelo indice hash ANTES de ela ser removida na conclusao. */
    auto designarEAgendar = [&](double agora) {
        std::vector<int> ids = engine.assignAll();
        for (int id : ids) {
            Task* t = (Task*)hash_table_get(engine.taskIndex(), id);
            if (t != nullptr) {
                double termino = agora + (double)t->exec_time_sec;
                conclusoes.push(Evento{termino, id});
            }
        }
    };

    for (Task* chegada : chegadas) {
        double tA = chegada->created_at;

        /* Processa todas as conclusoes que acontecem ate esta chegada. */
        while (!conclusoes.empty() && conclusoes.top().time <= tA) {
            Evento ev = conclusoes.top();
            conclusoes.pop();
            clock.advanceTo(ev.time);
            engine.completeTask(ev.id, ev.time);
            totalConclusoes++;
            /* funcionarios liberados (e eventuais filhas) podem assumir. */
            designarEAgendar(ev.time);
        }

        clock.advanceTo(tA);
        engine.submitTask(chegada);
        designarEAgendar(tA);

        long fila = engine.totalPending();
        if (fila > picoFila) picoFila = fila;
    }

    /* Drena as conclusoes restantes (e as filhas que elas geram). */
    while (!conclusoes.empty()) {
        Evento ev = conclusoes.top();
        conclusoes.pop();
        clock.advanceTo(ev.time);
        engine.completeTask(ev.id, ev.time);
        totalConclusoes++;
        designarEAgendar(ev.time);
    }

    /* ---------- 5) Relatorio final no console ---------- */
    std::printf("\n========== RESUMO DA SIMULACAO ==========\n");
    std::printf("Tempo virtual final : %.1f dias\n", clock.now() / 86400.0);
    std::printf("Tarefas do dataset  : %d\n", engine.originalCount());
    std::printf("Tarefas-filhas      : %d (geradas pela cadeia de spawn)\n",
                engine.spawnedCount());
    std::printf("Total processado    : %ld conclusoes\n", totalConclusoes);
    std::printf("Pico de fila pend.  : %ld tarefas\n", picoFila);
    std::printf("Fila pendente final : %d (esperado ~0)\n", engine.totalPending());

    std::printf("\n--- Estatisticas por departamento (operacao analitica 1) ---\n");
    std::printf("%-16s %8s %10s %10s   %s\n",
                "Departamento", "validas", "mediaExec", "desvio", "prioridades[1..5]");
    std::vector<Statistics::DeptStats> stats =
        Statistics::computeByDepartment(engine.ownedTasks());
    for (const auto& s : stats) {
        std::printf("%-16s %8d %9.1fs %9.1fs   [%d %d %d %d %d]",
                    department_name(s.dept), s.count, s.meanExec, s.stdExec,
                    s.priorityHist[1], s.priorityHist[2], s.priorityHist[3],
                    s.priorityHist[4], s.priorityHist[5]);
        if (s.corruptedSkipped > 0) {
            std::printf("  (%d corrompidas ignoradas)", s.corruptedSkipped);
        }
        std::printf("\n");
    }

    /* --- Operacao analitica 2: previsao de tendencia (media movel) ---
     * Alimentamos o previsor com as chegadas do dataset original (baldes
     * de 1 hora) e mostramos a previsao de carga para o proximo balde. */
    std::printf("\n--- Previsao de chegadas/hora (operacao analitica 2: media movel) ---\n");
    TrendForecaster forecaster(/*bucketSeconds=*/3600.0, /*window=*/6);
    for (Task* t : engine.ownedTasks()) {
        if (t->id < engine.originalCount() && !t->corrupted) {
            forecaster.recordArrival(t->department, t->created_at);
        }
    }
    std::printf("%-16s %12s %14s\n", "Departamento", "baldes(h)", "prev. prox. hora");
    for (int d = 0; d < DEPT_COUNT; d++) {
        Department dep = (Department)d;
        std::printf("%-16s %12d %14.2f\n",
                    department_name(dep), forecaster.bucketsRecorded(dep),
                    forecaster.forecastNextBucket(dep));
    }

    /* --- Operacao analitica 3: deteccao de outliers (k-NN da KD-Tree) ---
     * Para cada tarefa valida, comparamos seu tempo de execucao com a
     * media dos k vizinhos mais proximos no indice 2D; |z-score| > 3
     * marca uma tarefa atipica. */
    std::printf("\n--- Deteccao de outliers (operacao analitica 3: k-NN) ---\n");
    KDTree* kd = engine.clusterIndex();
    const int K = 8;
    const double Z = 3.0;
    long outliers = 0, avaliadas = 0;
    const Task* exemplo = nullptr;
    Outlier::Result exResult{};
    for (Task* t : engine.ownedTasks()) {
        if (t->corrupted) continue;
        Outlier::Result r = Outlier::analyze(kd, t, K, Z);
        avaliadas++;
        if (r.isOutlier) {
            outliers++;
            if (exemplo == nullptr) { exemplo = t; exResult = r; }
        }
    }
    std::printf("Tarefas avaliadas : %ld\n", avaliadas);
    std::printf("Outliers (|z|>%.0f) : %ld (%.2f%%)\n",
                Z, outliers, avaliadas ? 100.0 * outliers / avaliadas : 0.0);
    if (exemplo != nullptr) {
        std::printf("Exemplo: tarefa #%d (%s) exec=%ds, vizinhos media=%.1fs "
                    "desvio=%.1fs -> z=%.1f\n",
                    exemplo->id, department_name(exemplo->department),
                    exemplo->exec_time_sec, exResult.neighborMeanExec,
                    exResult.neighborStdExec, exResult.zscore);
    }

    std::printf("\nSimulacao concluida com sucesso.\n");
    return 0;
}
