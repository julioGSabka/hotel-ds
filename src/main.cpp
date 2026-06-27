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
#include <map>
#include <algorithm>
#include <string>
#include <cmath>

#include "engine/config_loader.hpp"
#include "engine/data_generator.hpp"
#include "engine/assignment_engine.hpp"
#include "engine/simulation_clock.hpp"
#include "analytics/statistics.hpp"
#include "analytics/trend_forecaster.hpp"
#include "analytics/outlier_detector.hpp"

extern "C" {
#include "core/hash_table.h"
#include "core/avl_tree.h"
#include "core/skip_list.h"
#include "core/union_find.h"
#include "core/naive_components.h"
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
    std::printf("Fila pendente final : %d (esperado 0)\n", engine.totalPending());

    /* --- Operacao analitica 1: estatisticas por departamento --- */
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
        if (s.corruptedSkipped > 0)
            std::printf("  (%d corrompidas ignoradas)", s.corruptedSkipped);
        std::printf("\n");
    }

    /* --- Operacao analitica 2: previsao de tendencia (media movel) ---
     * Alimentamos o previsor com as chegadas do dataset original (baldes
     * de 1 hora) e mostramos a previsao de carga para o proximo balde. */
    std::printf("\n--- Previsao de chegadas/hora (operacao analitica 2: media movel) ---\n");
    TrendForecaster forecaster(/*bucketSeconds=*/3600.0, /*window=*/6);
    for (Task* t : engine.ownedTasks()) {
        if (t->id < engine.originalCount() && !t->corrupted)
            forecaster.recordArrival(t->department, t->created_at);
    }
    std::printf("%-16s %12s %14s\n", "Departamento", "baldes(h)", "prev. prox. hora");
    for (int d = 0; d < DEPT_COUNT; d++) {
        Department dep = (Department)d;
        std::printf("%-16s %12d %14.2f\n",
                    department_name(dep), forecaster.bucketsRecorded(dep),
                    forecaster.forecastNextBucket(dep));
    }

    /* --- Operacao analitica 3: deteccao de outliers (k-NN da KD-Tree) ---
     *
     * Abordagem dual:
     *   z_local  = (exec - media_vizinhos) / desvio_vizinhos
     *              -- capta tarefas que destoam do SEU contexto local
     *   z_global = (exec - media_global)   / desvio_global
     *              -- capta tarefas nos extremos da distribuicao inteira
     *
     * Score final = max(|z_local|, |z_global|). Necessario porque a
     * KD-Tree usa (exec_time, priority) com escalas muito diferentes
     * (range exec=420 >> range prio=4): os vizinhos sempre tem exec
     * quase identico, tornando z_local pequeno para dados uniformes.
     * O z_global resolve isso capturando os extremos da distribuicao.
     * O KD-Tree continua sendo usado para encontrar os vizinhos (z_local
     * e viz.media/desvio mostrados na tabela). */
    std::printf("\n--- Deteccao de outliers (operacao analitica 3: k-NN + z-score) ---\n");
    KDTree* kd = engine.clusterIndex();
    const int    K     = 8;
    const double Z_LIM = 1.5;

    /* Calcula estatisticas globais de exec_time. */
    double sumE = 0.0, sumE2 = 0.0;
    long nv = 0;
    for (Task* t : engine.ownedTasks()) {
        if (t->corrupted) continue;
        double e = (double)t->exec_time_sec;
        sumE += e; sumE2 += e * e; nv++;
    }
    double gMean = (nv > 0) ? sumE / nv : 0.0;
    double gStd  = (nv > 0) ? std::sqrt(std::max(0.0, sumE2 / nv - gMean * gMean)) : 0.0;
    std::printf("Estatisticas globais : media=%.1fs  desvio=%.1fs  "
                "|z|_max_teorico=%.2f\n",
                gMean, gStd,
                gStd > 0 ? std::max((480.0 - gMean) / gStd,
                                    (gMean - 60.0)  / gStd) : 0.0);

    struct ZEntry { double absZ; const Task* task; Outlier::Result r; };
    std::vector<ZEntry> zEntries;
    zEntries.reserve(engine.ownedTasks().size());

    long outliers = 0, avaliadas = 0;
    for (Task* t : engine.ownedTasks()) {
        if (t->corrupted) continue;
        Outlier::Result r = Outlier::analyze(kd, t, K, Z_LIM, gMean, gStd);
        avaliadas++;
        if (r.isOutlier) outliers++;
        zEntries.push_back({std::fabs(r.zscore), t, r});
    }

    std::printf("Tarefas avaliadas    : %ld\n", avaliadas);
    std::printf("Outliers (|z|>%.1f)  : %ld (%.2f%%)\n",
                Z_LIM, outliers, avaliadas ? 100.0 * outliers / avaliadas : 0.0);

    /* Top-5 por score final (sempre exibidos para demonstrar a feature). */
    std::sort(zEntries.begin(), zEntries.end(),
              [](const ZEntry& a, const ZEntry& b){ return a.absZ > b.absZ; });
    std::printf("Top-5 tarefas mais discrepantes:\n");
    std::printf("  %-8s %-16s %8s %10s %8s %8s\n",
                "id", "depto", "exec(s)", "viz.media", "z-local", "z-global");
    int shown = 0;
    for (const auto& e : zEntries) {
        if (shown++ >= 5) break;
        std::printf("  %-8d %-16s %8d %10.1f %8.2f %8.2f%s\n",
                    e.task->id,
                    department_name(e.task->department),
                    e.task->exec_time_sec,
                    e.r.neighborMeanExec,
                    e.r.zLocal,
                    e.r.zGlobal,
                    e.r.isOutlier ? " [OUTLIER]" : "");
    }

    /* --- Indice ordenado em acao: range query no historico completo ---
     * AVL Tree e Skip List sao mantidos como indices de tarefas VIVAS
     * durante a simulacao (removidos conforme concluem). Para demonstrar
     * a consulta por faixa sobre o corpus completo, reinserimos todas as
     * tarefas historicas numa AVL e numa SkipList temporarias e executamos
     * a query "tarefas de alta prioridade (4-5) por departamento".
     * Os dois indices devem retornar exatamente os mesmos resultados. */
    std::printf("\n--- Indice ordenado: range query no historico (AVL + Skip List) ---\n");
    {
        AVLTree*  avl_h = avl_create();
        SkipList* sl_h  = skiplist_create();
        for (Task* t : engine.ownedTasks()) {
            if (!t->corrupted) {
                avl_insert(avl_h, t);
                skiplist_insert(sl_h, t);
            }
        }
        std::printf("Tarefas indexadas: AVL=%d  SkipList=%d\n",
                    avl_size(avl_h), skiplist_size(sl_h));

        std::printf("%-16s %12s %12s %10s\n",
                    "Departamento", "AVL(p4-5)", "Skip(p4-5)", "concordam?");
        Task* buf[100000];
        bool tudo_concorda = true;
        for (int d = 0; d < DEPT_COUNT; d++) {
            Department dep = (Department)d;
            int nA = avl_range_query(avl_h, dep, 4, 5, buf, (int)engine.ownedTasks().size());
            int nS = skiplist_range_query(sl_h, dep, 4, 5, buf, (int)engine.ownedTasks().size());
            bool ok = (nA == nS);
            if (!ok) tudo_concorda = false;
            std::printf("%-16s %12d %12d %10s\n",
                        department_name(dep), nA, nS, ok ? "sim" : "NAO");
        }
        std::printf("Conclusao: AVL e Skip List concordam em todos os departamentos: %s\n",
                    tudo_concorda ? "SIM" : "NAO");
        avl_destroy(avl_h);
        skiplist_destroy(sl_h);
    }

    /* --- Lineage de tarefas: Union-Find vs componentes ingenuos ---
     * O Union-Find rastreia em tempo quase-constante a qual "familia"
     * cada tarefa pertence. A NaiveComponents responde a mesma pergunta
     * refazendo uma BFS a cada consulta (baseline O(V+E)).
     * Aqui mostramos: quantas cadeias foram formadas, qual a maior, e
     * confirmamos que os dois indices concordam no numero de componentes. */
    std::printf("\n--- Lineage de tarefas (Union-Find vs NaiveComponents) ---\n");
    {
        int total = engine.originalCount() + engine.spawnedCount();
        UnionFind* uf = engine.lineage();

        /* Agrupa todos os ids pelo representante do conjunto. */
        std::map<int, int> tamanhos; /* representante -> tamanho do componente */
        for (int i = 0; i < total; i++)
            tamanhos[uf_find(uf, i)]++;

        int cadeias = 0, isoladas = 0, maiorCadeia = 0;
        for (const auto& kv : tamanhos) {
            if (kv.second > 1) { cadeias++; if (kv.second > maiorCadeia) maiorCadeia = kv.second; }
            else                  isoladas++;
        }

        int uf_comps = uf_count(uf);
        int nc_comps = nc_count(engine.naiveIndex());   /* BFS do zero */

        std::printf("Total de tarefas (orig + filhas) : %d\n", total);
        std::printf("Componentes (UF)                 : %d\n", uf_comps);
        std::printf("Componentes (BFS ingenua)        : %d\n", nc_comps);
        std::printf("UF e BFS concordam               : %s\n",
                    uf_comps == nc_comps ? "SIM" : "NAO");
        std::printf("Cadeias com > 1 tarefa           : %d\n", cadeias);
        std::printf("Tarefas isoladas (sem filhos)    : %d\n", isoladas);
        std::printf("Maior cadeia                     : %d tarefas\n", maiorCadeia);
    }

    std::printf("\nSimulacao concluida com sucesso.\n");
    return 0;
}
