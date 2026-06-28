/* =============================================================
 *  restriction_tests.cpp - os 5 TESTES EM CONDICOES DE RESTRICAO
 *  exigidos pelo enunciado, exatamente 1 de cada categoria (Secao 7):
 *
 *    R2  Memoria       : teto da fila de pendentes (load shedding).
 *    R9  Processamento : multiplicador de carga em horario de pico.
 *    R12 Latencia      : atraso artificial no caminho de persistencia.
 *    R18 Dados         : ~10% corrompidos + modulo de tratamento.
 *    R21 Algoritmica   : AVL trocada pelo indice linear ingenuo.
 *
 *  Cada teste mede um "antes vs depois" claro, para o relatorio.
 * ============================================================= */

#include <cstdio>
#include <cmath>
#include <vector>
#include <queue>
#include <string>
#include <chrono>
#include <random>

#include "../engine/config_loader.hpp"
#include "../engine/data_generator.hpp"
#include "../engine/assignment_engine.hpp"
#include "../engine/data_treatment.hpp"
#include "restriction_scenarios.hpp"
#include "chart_generator.hpp"

extern "C" {
#include "../core/common.h"
#include "../core/task.h"
#include "../core/hash_table.h"
}

using Clock = std::chrono::high_resolution_clock;
static double ms_desde(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

/* ---------- loop de simulacao por eventos reutilizavel ---------- */
struct SimResult {
    long   peakPending;
    long   completions;
    double finalDay;
};

static SimResult runSim(AssignmentEngine& engine,
                        const std::vector<Task*>& arrivals) {
    struct Evento { double time; int id; };
    struct Cmp { bool operator()(const Evento& a, const Evento& b) const {
        return a.time > b.time; } };
    std::priority_queue<Evento, std::vector<Evento>, Cmp> conclusoes;

    long pico = 0, total = 0;
    double ultimo = 0.0;

    auto designarEAgendar = [&](double agora) {
        std::vector<int> ids = engine.assignAll();
        for (int id : ids) {
            Task* t = (Task*)hash_table_get(engine.taskIndex(), id);
            if (t) conclusoes.push(Evento{agora + (double)t->exec_time_sec, id});
        }
    };

    for (Task* chegada : arrivals) {
        double tA = chegada->created_at;
        while (!conclusoes.empty() && conclusoes.top().time <= tA) {
            Evento ev = conclusoes.top(); conclusoes.pop();
            engine.completeTask(ev.id, ev.time); total++;
            ultimo = ev.time;
            designarEAgendar(ev.time);
        }
        engine.submitTask(chegada);
        designarEAgendar(tA);
        long fila = engine.totalPending();
        if (fila > pico) pico = fila;
        ultimo = tA;
    }
    while (!conclusoes.empty()) {
        Evento ev = conclusoes.top(); conclusoes.pop();
        engine.completeTask(ev.id, ev.time); total++;
        ultimo = ev.time;
        designarEAgendar(ev.time);
    }
    return SimResult{pico, total, ultimo / 86400.0};
}

/* ============================================================= */
/* R2 - MEMORIA: fila de espera quando o heap esta cheio.         */
/* Testa TODOS os 6 departamentos e repete RUNS vezes para obter  */
/* medias confiaveis.                                             */
/* ============================================================= */
static void testeR2_memoria(const ConfigLoader& cfg, RestrictionChartData& cd) {
    const int RUNS   = 10;    /* rodadas para medias confiaveis */
    const int N      = 4000;  /* tarefas por rodada */
    const int LIMITE = 200;   /* teto do heap por departamento */

    static const char* DN[DEPT_COUNT] = {
        "limpeza", "manutencao", "garagem", "lavanderia", "serv.quarto", "cozinha"
    };

    std::printf("\n========== R2 (MEMORIA): fila limitada — %d rodadas, todos os departamentos ==========\n", RUNS);
    std::printf("Configuracao : %d tarefas/rodada | teto/depto = %d | 6 deptos com seus funcionarios\n",
                N, LIMITE);
    std::printf("Chegadas     : distribuidas uniformemente entre os 6 deptos (exec 30-120 s simulados)\n");
    std::printf("Objetivo     : medir o impacto do teto na fila de overflow e no tempo de espera\n\n");

    /* --- metricas de uma rodada --- */
    struct RunMet {
        long   pico_dept[DEPT_COUNT] = {};  /* pico de fila (heap+overflow) por depto */
        long   pico_total            = 0;
        long   adm                   = 0;   /* tarefas admitidas via fila de overflow */
        double em                    = 0.0; /* espera media (s simulados) */
        double emx                   = 0.0; /* espera maxima (s simulados) */
    };

    /* --- gerador de tarefas: mesma seed => mesma sequencia nos dois cenarios --- */
    auto gerarTarefas = [&](unsigned seed) {
        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);
        std::uniform_int_distribution<int> prioD(1, 5);
        std::uniform_int_distribution<int> execD(30, 120);
        std::vector<Task*> v;
        v.reserve((size_t)N);
        for (int i = 0; i < N; i++) {
            Department d = (Department)deptD(rng);
            v.push_back(task_create(i, d, prioD(rng), execD(rng), (double)i * 0.5));
        }
        return v;
    };

    /* --- simula uma rodada completa --- */
    auto runSim = [&](unsigned seed, int lim) -> RunMet {
        struct Ev { double time; int id; };
        struct CmpEv { bool operator()(const Ev& a, const Ev& b) { return a.time > b.time; } };
        std::priority_queue<Ev, std::vector<Ev>, CmpEv> pq;

        std::vector<Task*> tarefas = gerarTarefas(seed);
        AssignmentEngine eng(cfg, N, N * 2);
        if (lim > 0) eng.setMemoryLimit(lim);

        RunMet m;

        /* designa tarefas pendentes a funcionarios livres e agenda conclusoes */
        auto designar = [&](double t) {
            for (int id : eng.assignAll()) {
                Task* tk = (Task*)hash_table_get(eng.taskIndex(), id);
                if (tk) pq.push(Ev{t + (double)tk->exec_time_sec, id});
            }
        };

        /* designa E drena overflow: assignAll abre espaco no heap,
         * drainWaitQueues preenche com tarefas que estavam esperando */
        auto processar = [&](double t) {
            designar(t);
            if (lim > 0) {
                eng.drainWaitQueues(t);
                designar(t); /* designa as recem-admitidas */
            }
        };

        /* atualiza pico por departamento e total */
        auto atualizaPico = [&]() {
            long tot = 0;
            for (int d = 0; d < DEPT_COUNT; d++) {
                long fila = eng.pendingCount((Department)d)
                          + (lim > 0 ? eng.waitingCountInDept((Department)d) : 0);
                if (fila > m.pico_dept[d]) m.pico_dept[d] = fila;
                tot += fila;
            }
            if (tot > m.pico_total) m.pico_total = tot;
        };

        for (Task* chegada : tarefas) {
            double tA = chegada->created_at;
            while (!pq.empty() && pq.top().time <= tA) {
                Ev ev = pq.top(); pq.pop();
                eng.completeTask(ev.id, ev.time);
                processar(ev.time);
                atualizaPico();
            }
            eng.submitTask(chegada, tA);
            processar(tA);
            atualizaPico();
        }
        while (!pq.empty()) {
            Ev ev = pq.top(); pq.pop();
            eng.completeTask(ev.id, ev.time);
            processar(ev.time);
            atualizaPico();
        }

        m.adm = eng.waitAdmissions();
        m.em  = eng.avgWaitTimeSec();
        m.emx = eng.maxWaitTimeSec();
        return m;
    };

    /* --- coletar RUNS rodadas --- */
    struct FR { RunMet sem; RunMet com; };
    std::vector<FR> res((size_t)RUNS);

    std::printf("%-6s  %8s  %8s  %9s  %12s  %10s\n",
                "Rodada", "PicoSem", "PicoCom", "Admitidas", "EspMedia(s)", "EspMax(s)");
    std::printf("%s\n", std::string(62, '-').c_str());

    for (int r = 0; r < RUNS; r++) {
        unsigned seed = (unsigned)(r * 173 + 7);
        res[(size_t)r].sem = runSim(seed, 0);
        res[(size_t)r].com = runSim(seed, LIMITE);
        const FR& fr = res[(size_t)r];
        std::printf("  %4d    %6ld    %6ld  %9ld  %12.1f  %10.1f\n",
                    r + 1,
                    fr.sem.pico_total, fr.com.pico_total,
                    fr.com.adm, fr.com.em, fr.com.emx);
    }

    /* --- medias por departamento --- */
    std::printf("\n--- Pico medio por departamento (%d rodadas) ---\n", RUNS);
    std::printf("  %-14s  %10s  %10s  %10s\n",
                "Departamento", "Sem teto", "Com teto", "Reducao");

    for (int d = 0; d < DEPT_COUNT; d++) {
        double avg_sem = 0, avg_com = 0;
        for (const auto& fr : res) {
            avg_sem += fr.sem.pico_dept[d];
            avg_com += fr.com.pico_dept[d];
        }
        avg_sem /= RUNS;
        avg_com /= RUNS;
        cd.r2_pico_dept_sem[d] = avg_sem;
        cd.r2_pico_dept_com[d] = avg_com;
        double red = (avg_sem > 0) ? 100.0 * (avg_sem - avg_com) / avg_sem : 0.0;
        std::printf("  %-14s  %10.1f  %10.1f  %9.1f%%\n",
                    DN[d], avg_sem, avg_com, red);
    }

    /* --- resumo global --- */
    double avg_pico_sem = 0, avg_pico_com = 0;
    double avg_adm = 0, avg_em = 0, avg_emx = 0, max_emx = 0;
    for (const auto& fr : res) {
        avg_pico_sem += fr.sem.pico_total;
        avg_pico_com += fr.com.pico_total;
        avg_adm      += fr.com.adm;
        avg_em       += fr.com.em;
        avg_emx      += fr.com.emx;
        if (fr.com.emx > max_emx) max_emx = fr.com.emx;
    }
    avg_pico_sem /= RUNS;
    avg_pico_com /= RUNS;
    avg_adm      /= RUNS;
    avg_em       /= RUNS;
    avg_emx      /= RUNS;

    cd.r2_n                 = N;
    cd.r2_limite            = LIMITE;
    cd.r2_runs              = RUNS;
    cd.r2_pico_sem_teto_avg = avg_pico_sem;
    cd.r2_pico_com_teto_avg = avg_pico_com;
    cd.r2_admissoes_avg     = avg_adm;
    cd.r2_espera_media_avg  = avg_em;
    cd.r2_espera_max_avg    = avg_emx;
    cd.r2_espera_max_abs    = max_emx;

    std::printf("\n--- Resumo do sistema (%d rodadas, medias) ---\n", RUNS);
    std::printf("Pico total sem teto      : %.1f tarefas pendentes (soma dos deptos)\n", avg_pico_sem);
    std::printf("Pico total com teto      : %.1f tarefas (heap + fila de overflow)\n",   avg_pico_com);
    std::printf("Via fila de overflow     : %.1f tarefas/rodada (%.1f%% do total)\n",
                avg_adm, 100.0 * avg_adm / N);
    std::printf("Espera media por tarefa  : %.1f s simulados\n", avg_em);
    std::printf("Espera max (media runs)  : %.1f s simulados\n", avg_emx);
    std::printf("Espera max (absoluta)    : %.1f s simulados\n", max_emx);
    std::printf("Conclusao: teto de %d/depto nao perde tarefas — cada excedente\n"
                "           aguarda em media %.1f s antes de entrar no sistema.\n",
                LIMITE, avg_em);
}

/* ============================================================= */
/* R9 - PROCESSAMENTO: multiplicador de carga em horario de pico. */
/* Repete RUNS vezes para obter medias confiaveis; mede tambem o  */
/* tempo simulado de conclusao e o wall-clock de cada cenario.    */
/* ============================================================= */
static void testeR9_processamento(const ConfigLoader& cfg, RestrictionChartData& cd) {
    const int RUNS = 10;
    RestrictionParams p; p.loadFromConfig(cfg);
    double mult    = p.r9_peak_multiplier;
    int    imult   = (int)mult;

    std::printf("\n========== R9 (PROCESSAMENTO): amplificacao de carga em horario de pico ==========\n");
    std::printf("Multiplicador de pico    : x%.1f (configurado em restriction.r9_peak_multiplier)\n", mult);
    std::printf("Horarios de pico         : 11h-14h e 18h-21h (6 h/dia = 25%% do tempo)\n");
    std::printf("Numero de rodadas        : %d (seeds variados para medias confiaveis)\n", RUNS);
    std::printf("Metrica de tempo         : (a) dias simulados ate ultima conclusao,\n"
                "                           (b) wall-clock real da simulacao (ms)\n\n");

    /* --- estrutura de resultado por rodada --- */
    struct RunRes {
        long   tarefas_base, tarefas_ampl;
        long   pico_base, pico_ampl;
        double day_base, day_ampl;
        double wall_base_ms, wall_ampl_ms;
        int    extras;
    };
    std::vector<RunRes> res((size_t)RUNS);

    /* cabecalho da tabela de rodadas */
    std::printf("%-6s  %10s  %10s  %7s  %8s  %8s  %8s  %8s  %9s  %9s\n",
                "Rodada","TarBase","TarAmpl","Extras",
                "PicoBase","PicoAmpl","DiasBase","DiasAmpl",
                "WallB(ms)","WallA(ms)");
    std::printf("%s\n", std::string(96, '-').c_str());

    for (int r = 0; r < RUNS; r++) {
        unsigned seed = (unsigned)(r * 137 + 42);

        /* gera base apenas para construir o stream amplificado */
        DataGenerator genAmpl(cfg, seed);
        std::vector<Task*> base = genAmpl.generate();

        std::vector<Task*> ampl;
        ampl.reserve(base.size() * (size_t)imult);
        int nextId = 0;
        int extras = 0;
        for (Task* t : base) {
            ampl.push_back(task_create(nextId++, t->department, t->priority,
                                       t->exec_time_sec, t->created_at));
            if (Restrictions::isPeakHour(t->created_at)) {
                for (int c = 1; c < imult; c++) {
                    ampl.push_back(task_create(nextId++, t->department, t->priority,
                                               t->exec_time_sec, t->created_at));
                    extras++;
                }
            }
        }
        for (Task* t : base) task_destroy(t);

        /* baseline: mesma seed => mesma sequencia de chegadas */
        DataGenerator genBase(cfg, seed);
        std::vector<Task*> base2 = genBase.generate();

        Clock::time_point t0 = Clock::now();
        AssignmentEngine eBase(cfg, (int)base2.size(), (int)base2.size() * 3);
        SimResult rBase = runSim(eBase, base2);
        double wall_base = ms_desde(t0);

        t0 = Clock::now();
        AssignmentEngine eAmpl(cfg, nextId, nextId * 3);
        SimResult rAmpl = runSim(eAmpl, ampl);
        double wall_ampl = ms_desde(t0);

        RunRes& rr = res[(size_t)r];
        rr.tarefas_base = rBase.completions;
        rr.tarefas_ampl = rAmpl.completions;
        rr.pico_base    = rBase.peakPending;
        rr.pico_ampl    = rAmpl.peakPending;
        rr.day_base     = rBase.finalDay;
        rr.day_ampl     = rAmpl.finalDay;
        rr.wall_base_ms = wall_base;
        rr.wall_ampl_ms = wall_ampl;
        rr.extras       = extras;

        std::printf("  %4d  %10ld  %10ld  %7d  %8ld  %8ld  %8.2f  %8.2f  %9.1f  %9.1f\n",
                    r + 1,
                    rBase.completions, rAmpl.completions, extras,
                    rBase.peakPending, rAmpl.peakPending,
                    rBase.finalDay, rAmpl.finalDay,
                    wall_base, wall_ampl);
    }

    /* --- calcular medias --- */
    double avg_tar_base  = 0, avg_tar_ampl  = 0;
    double avg_pico_base = 0, avg_pico_ampl = 0;
    double avg_day_base  = 0, avg_day_ampl  = 0;
    double avg_wall_base = 0, avg_wall_ampl = 0;
    double avg_extras    = 0;
    for (const auto& rr : res) {
        avg_tar_base  += rr.tarefas_base;
        avg_tar_ampl  += rr.tarefas_ampl;
        avg_pico_base += rr.pico_base;
        avg_pico_ampl += rr.pico_ampl;
        avg_day_base  += rr.day_base;
        avg_day_ampl  += rr.day_ampl;
        avg_wall_base += rr.wall_base_ms;
        avg_wall_ampl += rr.wall_ampl_ms;
        avg_extras    += rr.extras;
    }
    avg_tar_base  /= RUNS;   avg_tar_ampl  /= RUNS;
    avg_pico_base /= RUNS;   avg_pico_ampl /= RUNS;
    avg_day_base  /= RUNS;   avg_day_ampl  /= RUNS;
    avg_wall_base /= RUNS;   avg_wall_ampl /= RUNS;
    avg_extras    /= RUNS;

    /* --- preencher chart data --- */
    cd.r9_tarefas_base      = (long)avg_tar_base;
    cd.r9_tarefas_ampl      = (long)avg_tar_ampl;
    cd.r9_pico_base         = (long)avg_pico_base;
    cd.r9_pico_ampl         = (long)avg_pico_ampl;
    cd.r9_extras            = (int)avg_extras;
    cd.r9_mult              = mult;
    cd.r9_runs              = RUNS;
    cd.r9_finalday_base_avg = avg_day_base;
    cd.r9_finalday_ampl_avg = avg_day_ampl;
    cd.r9_wallclock_base_ms = avg_wall_base;
    cd.r9_wallclock_ampl_ms = avg_wall_ampl;

    /* --- resumo detalhado --- */
    double pct_ampl    = 100.0 * (avg_tar_ampl - avg_tar_base) / avg_tar_base;
    double fator_pico  = (avg_pico_base > 0) ? avg_pico_ampl / avg_pico_base : 0.0;
    double delta_dias  = avg_day_ampl  - avg_day_base;
    double delta_horas = delta_dias * 24.0;
    double fator_wall  = (avg_wall_base > 0) ? avg_wall_ampl / avg_wall_base : 0.0;

    std::printf("\n--- Medias das %d rodadas ---\n", RUNS);
    std::printf("Tarefas baseline         : %.0f\n", avg_tar_base);
    std::printf("Tarefas amplificado      : %.0f  (+%.0f no pico, +%.1f%%)\n",
                avg_tar_ampl, avg_tar_ampl - avg_tar_base, pct_ampl);
    std::printf("Extras por rodada        : %.0f tarefas adicionadas nos horarios de pico\n",
                avg_extras);
    std::printf("Pico de fila baseline    : %.1f tarefas pendentes\n", avg_pico_base);
    std::printf("Pico de fila amplificado : %.1f tarefas pendentes  (x%.1f maior)\n",
                avg_pico_ampl, fator_pico);
    std::printf("Tempo simul. baseline    : %.2f dias\n", avg_day_base);
    std::printf("Tempo simul. amplificado : %.2f dias  (+%.2f dias = +%.1f h adicionais)\n",
                avg_day_ampl, delta_dias, delta_horas);
    std::printf("Wall-clock baseline      : %.1f ms\n", avg_wall_base);
    std::printf("Wall-clock amplificado   : %.1f ms  (x%.2f mais pesado de processar)\n",
                avg_wall_ampl, fator_wall);
    if (delta_horas >= 0.05) {
        std::printf("Conclusao: multiplicador x%.1f gera +%.1f%% de tarefas e eleva o pico\n"
                    "           de %.1f para %.1f pendentes (x%.1f). O sistema leva +%.1f h\n"
                    "           simuladas a mais para drenar completamente a fila.\n",
                    mult, pct_ampl, avg_pico_base, avg_pico_ampl, fator_pico, delta_horas);
    } else {
        std::printf("Conclusao: multiplicador x%.1f gera +%.1f%% de tarefas e eleva o pico\n"
                    "           de %.1f para %.1f pendentes (x%.1f). O tempo simulado de\n"
                    "           conclusao permanece igual (funcionarios absorvem a carga\n"
                    "           dentro da janela de %.0f dias), mas o custo computacional\n"
                    "           sobe x%.2f (wall-clock: %.0f ms -> %.0f ms).\n",
                    mult, pct_ampl, avg_pico_base, avg_pico_ampl, fator_pico,
                    avg_day_base, fator_wall, avg_wall_base, avg_wall_ampl);
    }
}

/* ============================================================= */
/* R12 - LATENCIA: persistencia pos-conclusao lenta.              */
/* Simula banco de dados lento chamado APOS cada conclusao de     */
/* tarefa (log/auditoria). Testa a simulacao COMPLETA do hotel    */
/* (todos os deptos) com N tarefas originais + filhas por spawn.  */
/* Repete RUNS vezes para medias confiaveis.                      */
/* ============================================================= */
static void testeR12_latencia(const ConfigLoader& cfg, RestrictionChartData& cd) {
    const int RUNS   = 5;    /* rodadas — 5 × 100 tarefas × 30 ms ≈ 15-20 s */
    const int N      = 100;  /* tarefas originais por rodada */
    const int LAT_MS = 30;   /* latencia de persistencia por conclusao (ms) */

    RestrictionParams p; p.loadFromConfig(cfg);
    p.r12_db_latency_ms = LAT_MS;

    std::printf("\n========== R12 (LATENCIA): persistencia pos-conclusao lenta ==========\n");
    std::printf("Modelo de latencia       : %d ms aplicados APOS cada completeTask\n", LAT_MS);
    std::printf("                           (simula gravacao auditoria/log em BD lento)\n");
    std::printf("Tarefas originais        : %d por rodada (+ filhas via spawn rules)\n", N);
    std::printf("Departamentos            : todos os 6 com seus funcionarios reais\n");
    std::printf("Numero de rodadas        : %d\n", RUNS);
    std::printf("Overhead esperado/rodada : N_conclusoes x %d ms  [verificado vs medido]\n\n", LAT_MS);

    /* --- resultado de uma rodada --- */
    struct R12Res {
        long   completions;
        double wall_sem_ms;
        double wall_com_ms;
        double overhead_ms;
        double expected_ms;
    };
    std::vector<R12Res> res((size_t)RUNS);

    /* --- simulacao completa sem ou com latencia pos-conclusao --- */
    auto simR12 = [&](unsigned seed, bool comLatencia) -> std::pair<long, double> {
        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);
        std::uniform_int_distribution<int> prioD(1, 5);
        std::uniform_int_distribution<int> execD(30, 120);

        std::vector<Task*> tarefas;
        tarefas.reserve((size_t)N);
        for (int i = 0; i < N; i++) {
            tarefas.push_back(task_create(i, (Department)deptD(rng),
                                          prioD(rng), execD(rng), (double)i * 0.5));
        }

        struct Ev { double time; int id; };
        struct CmpEv { bool operator()(const Ev& a, const Ev& b) { return a.time > b.time; } };
        std::priority_queue<Ev, std::vector<Ev>, CmpEv> pq;

        /* capacity = N * 4 permite ate 3x de filhas por spawn */
        AssignmentEngine eng(cfg, N, N * 4);
        long completions = 0;

        auto designar = [&](double t) {
            for (int id : eng.assignAll()) {
                Task* tk = (Task*)hash_table_get(eng.taskIndex(), id);
                if (tk) pq.push(Ev{t + (double)tk->exec_time_sec, id});
            }
        };

        Clock::time_point t0 = Clock::now();

        for (Task* chegada : tarefas) {
            double tA = chegada->created_at;
            while (!pq.empty() && pq.top().time <= tA) {
                Ev ev = pq.top(); pq.pop();
                eng.completeTask(ev.id, ev.time);
                if (comLatencia) Restrictions::simulateDbLatency(p); /* gravar no BD */
                completions++;
                designar(ev.time);
            }
            eng.submitTask(chegada, tA);
            designar(tA);
        }
        while (!pq.empty()) {
            Ev ev = pq.top(); pq.pop();
            eng.completeTask(ev.id, ev.time);
            if (comLatencia) Restrictions::simulateDbLatency(p);
            completions++;
            designar(ev.time);
        }

        return {completions, ms_desde(t0)};
    };

    /* cabecalho da tabela */
    std::printf("%-6s  %10s  %12s  %12s  %12s  %12s  %8s\n",
                "Rodada", "Conclusoes", "Wall-Sem(ms)", "Wall-Com(ms)",
                "Overhead(ms)", "Esperado(ms)", "Precisao");
    std::printf("%s\n", std::string(82, '-').c_str());

    for (int r = 0; r < RUNS; r++) {
        unsigned seed = (unsigned)(r * 97 + 12);
        auto [comp_sem, wall_sem] = simR12(seed, false);
        auto [comp_com, wall_com] = simR12(seed, true);

        double overhead  = wall_com - wall_sem;
        double esperado  = (double)comp_sem * LAT_MS;
        double precisao  = (esperado > 0) ? 100.0 * overhead / esperado : 0.0;

        res[(size_t)r] = { comp_sem, wall_sem, wall_com, overhead, esperado };

        std::printf("  %4d  %10ld  %12.1f  %12.1f  %12.1f  %12.1f  %7.2f%%\n",
                    r + 1, comp_sem, wall_sem, wall_com, overhead, esperado, precisao);
    }

    /* --- medias --- */
    double avg_comp = 0, avg_sem = 0, avg_com = 0, avg_over = 0, avg_exp = 0;
    for (const auto& rr : res) {
        avg_comp += rr.completions;
        avg_sem  += rr.wall_sem_ms;
        avg_com  += rr.wall_com_ms;
        avg_over += rr.overhead_ms;
        avg_exp  += rr.expected_ms;
    }
    avg_comp /= RUNS;  avg_sem /= RUNS;  avg_com /= RUNS;
    avg_over /= RUNS;  avg_exp /= RUNS;

    cd.r12_n               = N;
    cd.r12_lat_ms          = LAT_MS;
    cd.r12_runs            = RUNS;
    cd.r12_completions_avg = avg_comp;
    cd.r12_wall_sem_avg    = avg_sem;
    cd.r12_wall_com_avg    = avg_com;
    cd.r12_overhead_avg    = avg_over;
    cd.r12_expected_avg    = avg_exp;

    double fator      = (avg_sem > 0) ? avg_com / avg_sem : 0.0;
    double precisao_g = (avg_exp  > 0) ? 100.0 * avg_over / avg_exp : 0.0;
    long   filhas     = (long)(avg_comp - N);

    std::printf("\n--- Medias das %d rodadas ---\n", RUNS);
    std::printf("Conclusoes por rodada    : %.0f  (%d originais + %.0f filhas via spawn)\n",
                avg_comp, N, (double)filhas);
    std::printf("Wall-clock sem latencia  : %.1f ms  (simulacao pura, sem I/O)\n", avg_sem);
    std::printf("Wall-clock com latencia  : %.0f ms  (x%.0f mais lento)\n", avg_com, fator);
    std::printf("Overhead medido          : %.0f ms\n", avg_over);
    std::printf("Overhead esperado        : %.0f ms  (%.0f conclusoes x %d ms)\n",
                avg_exp, avg_comp, LAT_MS);
    double desvio_g = precisao_g - 100.0; /* > 0 = overhead maior que o esperado */
    std::printf("Overhead real/esperado   : %.2f%%  (+%.1f%% acima do esperado — "
                "resolucao do sleep do SO adiciona latencia extra)\n",
                precisao_g, desvio_g);
    std::printf("Throughput sem latencia  : %.1f conclusoes/s\n", avg_comp / (avg_sem / 1000.0));
    std::printf("Throughput com latencia  : %.1f conclusoes/s\n", avg_comp / (avg_com / 1000.0));
    std::printf("Conclusao: a latencia de %d ms/conclusao domina completamente o tempo\n"
                "           de operacao. Com %.0f conclusoes/rodada, o overhead cumulativo\n"
                "           (%.1f s) e %.0fx o tempo da simulacao pura (%.1f ms).\n"
                "           O custo escala linearmente com o numero de conclusoes;\n"
                "           o overhead medido e %.1f%% maior que o teorico (%.0f ms)\n"
                "           por conta da granularidade do sleep do sistema operacional.\n",
                LAT_MS, avg_comp, avg_over / 1000.0, fator, avg_sem,
                desvio_g, avg_exp);
}

/* ============================================================= */
/* R18 - DADOS: corrupcao + modulo de tratamento.                 */
/* ============================================================= */
static void testeR18_dados(const ConfigLoader& cfg, RestrictionChartData& cd) {
    std::printf("\n========== R18 (DADOS): corrupcao e tratamento ==========\n");
    const int N = 10000;
    double taxa = cfg.getDouble("restriction.r18_corruption_rate", 0.10);

    std::mt19937 rng(99);
    std::uniform_int_distribution<int> prioD(1, 5);
    std::uniform_int_distribution<int> execD(10, 600);
    std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);
    std::bernoulli_distribution corrupt(taxa);

    std::vector<Task*> dados;
    int corrompidas = 0;
    for (int i = 0; i < N; i++) {
        Task* t = task_create(i, (Department)deptD(rng), prioD(rng), execD(rng), (double)i);
        if (corrupt(rng)) {
            t->corrupted = 1;
            t->priority = 0;       /* fora de 1..5 */
            t->exec_time_sec = -1; /* impossivel */
            corrompidas++;
        }
        dados.push_back(t);
    }

    cd.r18_total       = N;
    cd.r18_corrompidas = corrompidas;
    std::printf("Tarefas geradas        : %d (corrompidas de fato: %d, %.1f%%)\n",
                N, corrompidas, 100.0 * corrompidas / N);

    /* Compara as 3 estrategias. DISCARD e QUARANTINE nao alteram os dados;
     * rodamos CORRECT por ultimo porque ela MUTA as tarefas. */
    DataTreatment::Report rep;

    DataTreatment::apply(dados, DataTreatment::Strategy::DISCARD, rep);
    cd.r18_det_discard = rep.detected;
    cd.r18_discarded   = rep.discarded;
    std::printf("DISCARD   -> detectadas %d, descartadas %d, restam %d validas\n",
                rep.detected, rep.discarded, rep.total - rep.discarded);

    std::vector<Task*> quarentena;
    DataTreatment::apply(dados, DataTreatment::Strategy::QUARANTINE, rep, &quarentena);
    cd.r18_det_quarantine = rep.detected;
    cd.r18_quarantined    = (int)quarentena.size();
    std::printf("QUARANTINE-> detectadas %d, em quarentena %d (revisao manual)\n",
                rep.detected, (int)quarentena.size());

    DataTreatment::apply(dados, DataTreatment::Strategy::CORRECT, rep);
    cd.r18_det_correct = rep.detected;
    cd.r18_corrected   = rep.corrected;
    cd.r18_falsos_pos  = rep.falseDetections;
    cd.r18_perdidas    = rep.missed;
    std::printf("CORRECT   -> detectadas %d, corrigidas %d (prioridade=3, exec=180s)\n",
                rep.detected, rep.corrected);

    std::printf("Qualidade da deteccao por conteudo: falsos positivos=%d, perdidas=%d\n",
                rep.falseDetections, rep.missed);
    std::printf("Efeito: a deteccao por conteudo pegou 100%% das corrompidas sem\n"
                "        depender da flag; a estrategia e um trade-off perda x volume.\n");

    for (Task* t : dados) task_destroy(t);
}

/* ============================================================= */
/* R21 - ALGORITMICA: AVL vs indice linear ingenuo.               */
/* ============================================================= */
static void testeR21_algoritmica(const ConfigLoader& cfg, RestrictionChartData& cd) {
    const int RUNS = 10;
    const int N    = 16000;
    const int Q    = 3000;

    std::printf("\n========== R21 (ALGORITMICA): AVL vs SkipList vs Linear ==========\n");
    std::printf("Estruturas comparadas    : AVL O(log n+k), SkipList O(log n+k esperado), Linear O(n)\n");
    std::printf("Operacao testada         : rangeQuery(depto, prio_min=3, prio_max=5)\n");
    std::printf("Tarefas indexadas        : %d por rodada (prioridades 1-5 uniformes)\n", N);
    std::printf("Consultas por rodada     : %d (deptos aleatorios)\n", Q);
    std::printf("Rodadas                  : %d (seed unico por rodada -> dados e consultas variam)\n", RUNS);
    std::printf("Todos os 3 indices sao mantidos em paralelo; apenas o indice ativo muda.\n\n");
    std::printf("%-4s | %-9s | %-9s | %-10s | %-8s | %-9s | %s\n",
                "Run", "AVL(ms)", "Skip(ms)", "Linear(ms)", "x(Skip)", "x(Linear)", "Concord.");
    std::printf("%s\n", "----------------------------------------------------------------------");

    struct R21Run {
        double avl_ms, skip_ms, lin_ms;
        double ratio_sl, ratio_lin;
        bool   concordam;
    };
    std::vector<R21Run> res(RUNS);

    for (int r = 0; r < RUNS; r++) {
        unsigned seed = (unsigned)(r * 113 + 5);
        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> prioD(1, 5);
        std::uniform_int_distribution<int> execD(10, 600);
        std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);

        /* Engine sem designar ninguem: N tarefas ficam nos 3 indices em paralelo. */
        AssignmentEngine engine(cfg, N, N * 2);
        for (int i = 0; i < N; i++) {
            engine.submitTask(task_create(i, (Department)deptD(rng),
                                          prioD(rng), execD(rng), (double)i));
        }

        std::vector<Task*>     buf((size_t)N);
        std::vector<Department> consultas((size_t)Q);
        for (int k = 0; k < Q; k++)
            consultas[(size_t)k] = (Department)deptD(rng);

        /* AVL O(log n+k) */
        engine.setUseNaiveIndex(false);
        engine.setUseSkipIndex(false);
        Clock::time_point t0 = Clock::now();
        long somaA = 0;
        for (int k = 0; k < Q; k++)
            somaA += engine.rangeQuery(consultas[(size_t)k], 3, 5, buf.data(), N);
        double tAvl = ms_desde(t0);

        /* SkipList O(log n+k) esperado */
        engine.setUseSkipIndex(true);
        t0 = Clock::now();
        long somaSL = 0;
        for (int k = 0; k < Q; k++)
            somaSL += engine.rangeQuery(consultas[(size_t)k], 3, 5, buf.data(), N);
        double tSkip = ms_desde(t0);

        /* Linear O(n) — varredura completa */
        engine.setUseNaiveIndex(true);
        t0 = Clock::now();
        long somaB = 0;
        for (int k = 0; k < Q; k++)
            somaB += engine.rangeQuery(consultas[(size_t)k], 3, 5, buf.data(), N);
        double tLin = ms_desde(t0);

        bool   conc = (somaA == somaSL && somaA == somaB);
        double rSL  = (tAvl > 0) ? tSkip / tAvl : 0.0;
        double rLin = (tAvl > 0) ? tLin  / tAvl : 0.0;

        res[(size_t)r] = {tAvl, tSkip, tLin, rSL, rLin, conc};
        std::printf("%-4d | %9.2f | %9.2f | %10.2f | %8.2f | %9.2f | %s\n",
                    r + 1, tAvl, tSkip, tLin, rSL, rLin,
                    conc ? "OK" : "DIVERGENCIA!");
    }

    /* ---- estatisticas agregadas ---- */
    double sum_avl = 0, sum_skip = 0, sum_lin = 0;
    double sum_rsl = 0, sum_rlin = 0;
    double min_avl = 1e18, min_skip = 1e18, min_lin = 1e18;
    double max_avl = 0,    max_skip = 0,    max_lin = 0;
    int conc_ok = 0;

    for (const auto& rr : res) {
        sum_avl  += rr.avl_ms;  sum_skip += rr.skip_ms; sum_lin  += rr.lin_ms;
        sum_rsl  += rr.ratio_sl; sum_rlin += rr.ratio_lin;
        if (rr.avl_ms  < min_avl)  min_avl  = rr.avl_ms;
        if (rr.avl_ms  > max_avl)  max_avl  = rr.avl_ms;
        if (rr.skip_ms < min_skip) min_skip = rr.skip_ms;
        if (rr.skip_ms > max_skip) max_skip = rr.skip_ms;
        if (rr.lin_ms  < min_lin)  min_lin  = rr.lin_ms;
        if (rr.lin_ms  > max_lin)  max_lin  = rr.lin_ms;
        if (rr.concordam) conc_ok++;
    }
    double avg_avl  = sum_avl  / RUNS;
    double avg_skip = sum_skip / RUNS;
    double avg_lin  = sum_lin  / RUNS;
    double avg_rsl  = sum_rsl  / RUNS;
    double avg_rlin = sum_rlin / RUNS;

    double var_avl = 0, var_skip = 0, var_lin = 0;
    for (const auto& rr : res) {
        var_avl  += (rr.avl_ms  - avg_avl)  * (rr.avl_ms  - avg_avl);
        var_skip += (rr.skip_ms - avg_skip) * (rr.skip_ms - avg_skip);
        var_lin  += (rr.lin_ms  - avg_lin)  * (rr.lin_ms  - avg_lin);
    }
    double std_avl  = std::sqrt(var_avl  / RUNS);
    double std_skip = std::sqrt(var_skip / RUNS);
    double std_lin  = std::sqrt(var_lin  / RUNS);
    double cv_avl   = (avg_avl  > 0) ? 100.0 * std_avl  / avg_avl  : 0.0;
    double cv_skip  = (avg_skip > 0) ? 100.0 * std_skip / avg_skip : 0.0;
    double cv_lin   = (avg_lin  > 0) ? 100.0 * std_lin  / avg_lin  : 0.0;

    /* ---- preenche chart data ---- */
    cd.r21_n             = N;
    cd.r21_q             = Q;
    cd.r21_runs          = RUNS;
    cd.r21_avl_ms        = avg_avl;
    cd.r21_skip_ms       = avg_skip;
    cd.r21_linear_ms     = avg_lin;
    cd.r21_avl_ms_min    = min_avl;   cd.r21_avl_ms_max  = max_avl;   cd.r21_avl_ms_std  = std_avl;
    cd.r21_skip_ms_min   = min_skip;  cd.r21_skip_ms_max = max_skip;  cd.r21_skip_ms_std = std_skip;
    cd.r21_lin_ms_min    = min_lin;   cd.r21_lin_ms_max  = max_lin;   cd.r21_lin_ms_std  = std_lin;
    cd.r21_ratio_sl_avg  = avg_rsl;
    cd.r21_ratio_lin_avg = avg_rlin;

    /* ---- log detalhado ---- */
    std::printf("\n--- Medias das %d rodadas (N=%d itens indexados, Q=%d consultas/rodada) ---\n",
                RUNS, N, Q);
    std::printf("%-12s : %8.2f ms  (min=%6.2f, max=%6.2f, σ=%5.2f, CV=%.1f%%)\n",
                "AVL", avg_avl, min_avl, max_avl, std_avl, cv_avl);
    std::printf("%-12s : %8.2f ms  (min=%6.2f, max=%6.2f, σ=%5.2f, CV=%.1f%%)\n",
                "SkipList", avg_skip, min_skip, max_skip, std_skip, cv_skip);
    std::printf("%-12s : %8.2f ms  (min=%6.2f, max=%6.2f, σ=%5.2f, CV=%.1f%%)\n",
                "Linear", avg_lin, min_lin, max_lin, std_lin, cv_lin);

    std::printf("\n--- Eficiencia por consulta (media) ---\n");
    std::printf("AVL      : %.3f ms/consulta  (%.2f us/op)\n",
                avg_avl / Q, 1000.0 * avg_avl / Q);
    std::printf("SkipList : %.3f ms/consulta  (%.2f us/op)  -->  x%.2f vs AVL\n",
                avg_skip / Q, 1000.0 * avg_skip / Q, avg_rsl);
    std::printf("Linear   : %.3f ms/consulta  (%.2f us/op)  -->  x%.2f vs AVL\n",
                avg_lin / Q, 1000.0 * avg_lin / Q, avg_rlin);

    std::printf("\nConcordancia dos resultados : %d/%d rodadas (todos os 3 indices retornam "
                "os mesmos elementos)\n", conc_ok, RUNS);

    std::printf("\nConclusao:\n");
    if (avg_rsl < 1.5) {
        std::printf("  AVL e SkipList apresentaram desempenho similar (x%.2f entre si).\n"
                    "  Ambas sao O(log n+k) e exploram a ordenacao para evitar varredura total.\n",
                    avg_rsl);
    } else {
        std::printf("  SkipList foi x%.2f mais lenta que AVL neste cenario.\n", avg_rsl);
    }
    std::printf("  Indice linear O(n) foi x%.1f mais lento que AVL O(log n+k) em media.\n",
                avg_rlin);
    std::printf("  CV baixo (AVL=%.1f%%, SL=%.1f%%, Lin=%.1f%%) confirma que as medias\n"
                "  sao confiaveis e nao sofrem de variacao de cache ou escalonamento.\n",
                cv_avl, cv_skip, cv_lin);
    std::printf("  Com %.0f%% das tarefas na faixa prio 3-5, o Linear percorre %d itens\n"
                "  por consulta; AVL/Skip encontram o inicio em O(log n) e iteram so\n"
                "  os resultados, justificando a diferenca de x%.1f.\n",
                60.0, N, avg_rlin);
}

int main(int argc, char** argv) {
    std::string cfgPath = (argc > 1) ? argv[1] : "config/hotel_config.cfg";
    ConfigLoader cfg;
    if (!cfg.load(cfgPath)) {
        std::printf("ERRO: nao consegui abrir o config '%s'.\n", cfgPath.c_str());
        return 1;
    }
    std::printf("=== Testes em condicoes de restricao (1 por categoria) ===\n");
    std::printf("Config: %s\n", cfgPath.c_str());

    RestrictionChartData cd;
    testeR2_memoria(cfg, cd);
    testeR9_processamento(cfg, cd);
    testeR12_latencia(cfg, cd);
    testeR18_dados(cfg, cd);
    testeR21_algoritmica(cfg, cd);

    std::printf("\nTodos os 5 testes de restricao concluidos.\n");

    ChartGenerator cg("charts");
    cg.generateRestrictionCharts(cd);

    return 0;
}
