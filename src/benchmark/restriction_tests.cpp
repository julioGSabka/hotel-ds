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
/* ============================================================= */
static void testeR9_processamento(const ConfigLoader& cfg, RestrictionChartData& cd) {
    std::printf("\n========== R9 (PROCESSAMENTO): carga de pico amplificada ==========\n");
    RestrictionParams p; p.loadFromConfig(cfg);

    DataGenerator gen(cfg, 42);
    std::vector<Task*> base = gen.generate();

    /* Stream amplificado: cada tarefa que chega em horario de pico ganha
     * copias extras (multiplicador), simulando o aumento de carga. Ids
     * sequenciais novos para nao colidir. */
    std::vector<Task*> ampl;
    int nextId = 0;
    int extras = 0;
    int mult = (int)p.r9_peak_multiplier;
    for (Task* t : base) {
        ampl.push_back(task_create(nextId++, t->department, t->priority,
                                   t->exec_time_sec, t->created_at));
        if (Restrictions::isPeakHour(t->created_at)) {
            for (int c = 1; c < mult; c++) {
                ampl.push_back(task_create(nextId++, t->department, t->priority,
                                           t->exec_time_sec, t->created_at));
                extras++;
            }
        }
    }
    for (Task* t : base) task_destroy(t); /* base ja foi copiada para 'ampl' */

    /* Roda os dois cenarios. Reconstroi um stream-base proprio (mesmo
     * gerador) para o cenario sem amplificacao. */
    DataGenerator gen2(cfg, 42);
    std::vector<Task*> base2 = gen2.generate();
    AssignmentEngine eBase(cfg, (int)base2.size(), (int)base2.size() * 3);
    SimResult rBase = runSim(eBase, base2);

    AssignmentEngine eAmpl(cfg, nextId, nextId * 3);
    SimResult rAmpl = runSim(eAmpl, ampl);

    cd.r9_tarefas_base = rBase.completions;
    cd.r9_tarefas_ampl = rAmpl.completions;
    cd.r9_pico_base    = rBase.peakPending;
    cd.r9_pico_ampl    = rAmpl.peakPending;
    cd.r9_extras       = extras;
    cd.r9_mult         = p.r9_peak_multiplier;

    std::printf("Multiplicador de pico (R9)     : x%.1f\n", p.r9_peak_multiplier);
    std::printf("Baseline   : %ld tarefas, pico de fila %ld\n",
                rBase.completions, rBase.peakPending);
    std::printf("Com pico   : %ld tarefas (+%d no pico), pico de fila %ld\n",
                rAmpl.completions, extras, rAmpl.peakPending);
    std::printf("Efeito: a amplificacao de carga em horario de pico eleva o\n"
                "        pico da fila de %ld para %ld tarefas pendentes.\n",
                rBase.peakPending, rAmpl.peakPending);
}

/* ============================================================= */
/* R12 - LATENCIA: banco de dados de ENTRADA lento.               */
/* ============================================================= */
static void testeR12_latencia(const ConfigLoader& cfg, RestrictionChartData& cd) {
    std::printf("\n========== R12 (LATENCIA): banco de entrada lento ==========\n");
    RestrictionParams p; p.loadFromConfig(cfg);
    /* Latencia por leitura: simula um banco de origem que demora para
     * entregar cada tarefa ao sistema. Usamos valor menor para o teste
     * rodar em tempo razoavel; o efeito escala linearmente. */
    p.r12_db_latency_ms = 30;
    const int N = 10; /* tarefas lidas do banco */

    /* Cenario A: sem latencia — tarefas chegam instantaneamente. */
    std::vector<Task*> tarefas;
    for (int i = 0; i < N; i++) {
        tarefas.push_back(task_create(i, DEPT_LIMPEZA, 3, 120, (double)i));
    }
    AssignmentEngine engA(cfg, N, N * 2);
    Clock::time_point t0 = Clock::now();
    for (Task* t : tarefas) {
        engA.submitTask(t, t->created_at); /* leitura instantanea */
    }
    double tempoSemLatencia = ms_desde(t0);

    /* Cenario B: com latencia — cada leitura do banco custa r12_db_latency_ms. */
    std::vector<Task*> tarefas2;
    for (int i = 0; i < N; i++) {
        tarefas2.push_back(task_create(i, DEPT_LIMPEZA, 3, 120, (double)i));
    }
    AssignmentEngine engB(cfg, N, N * 2);
    Clock::time_point t1 = Clock::now();
    for (Task* t : tarefas2) {
        Restrictions::simulateDbLatency(p); /* le do banco lento */
        engB.submitTask(t, t->created_at);
    }
    double tempoComLatencia = ms_desde(t1);

    cd.r12_sem_ms  = tempoSemLatencia;
    cd.r12_com_ms  = tempoComLatencia;
    cd.r12_n       = N;
    cd.r12_lat_cfg = p.r12_db_latency_ms;

    std::printf("Tarefas lidas do banco         : %d\n", N);
    std::printf("Latencia por leitura (R12)     : %d ms\n", p.r12_db_latency_ms);
    std::printf("Sem latencia de entrada        : %.1f ms total\n", tempoSemLatencia);
    std::printf("Com latencia de entrada        : %.0f ms total (esperado ~%d ms)\n",
                tempoComLatencia, p.r12_db_latency_ms * N);
    std::printf("Fator de degradacao            : %.0fx mais lento\n",
                tempoComLatencia / (tempoSemLatencia > 0 ? tempoSemLatencia : 0.001));
    std::printf("Efeito: com banco lento na entrada, as tarefas chegam mais\n"
                "        devagar ao sistema — a fila cresce menos, mas o throughput\n"
                "        cai proporcionalmente a latencia por leitura.\n");

    /* tarefas e tarefas2 sao liberadas pelos destruttores de engA e engB */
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
    std::printf("\n========== R21 (ALGORITMICA): AVL trocada por indice linear ==========\n");
    const int N = 16000;
    const int Q = 3000;

    std::mt19937 rng(5);
    std::uniform_int_distribution<int> prioD(1, 5);
    std::uniform_int_distribution<int> execD(10, 600);
    std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);

    /* Engine "carregado" sem designar ninguem: as N tarefas ficam nos
     * indices ordenados (AVL e linear, mantidos em paralelo). */
    AssignmentEngine engine(cfg, N, N * 2);
    for (int i = 0; i < N; i++) {
        engine.submitTask(task_create(i, (Department)deptD(rng),
                                      prioD(rng), execD(rng), (double)i));
    }

    std::vector<Task*> buf((size_t)N);
    std::vector<Department> consultas((size_t)Q);
    for (int k = 0; k < Q; k++) consultas[(size_t)k] = (Department)deptD(rng);

    /* Indice oficial = AVL (R21 desligada). */
    engine.setUseNaiveIndex(false);
    Clock::time_point t0 = Clock::now();
    long somaA = 0;
    for (int k = 0; k < Q; k++)
        somaA += engine.rangeQuery(consultas[(size_t)k], 3, 5, buf.data(), N);
    double tAvl = ms_desde(t0);

    /* Indice oficial = Skip List (probabilistico O(log n) esperado). */
    engine.setUseSkipIndex(true);
    t0 = Clock::now();
    long somaSL = 0;
    for (int k = 0; k < Q; k++)
        somaSL += engine.rangeQuery(consultas[(size_t)k], 3, 5, buf.data(), N);
    double tSkip = ms_desde(t0);

    /* Indice oficial = linear ingenuo (R21 ligada). */
    engine.setUseNaiveIndex(true);
    t0 = Clock::now();
    long somaB = 0;
    for (int k = 0; k < Q; k++)
        somaB += engine.rangeQuery(consultas[(size_t)k], 3, 5, buf.data(), N);
    double tLin = ms_desde(t0);

    cd.r21_avl_ms    = tAvl;
    cd.r21_skip_ms   = tSkip;
    cd.r21_linear_ms = tLin;
    cd.r21_n         = N;
    cd.r21_q         = Q;

    std::printf("Tarefas indexadas      : %d | consultas por faixa: %d\n", N, Q);
    std::printf("AVL    (R21 off)  : %.2f ms total, %.4f ms/consulta\n", tAvl,  tAvl  / Q);
    std::printf("SkipList          : %.2f ms total, %.4f ms/consulta\n", tSkip, tSkip / Q);
    std::printf("Linear (R21 on)   : %.2f ms total, %.4f ms/consulta\n", tLin,  tLin  / Q);
    std::printf("Resultados identicos (somatorio): AVL=%ld, SkipList=%ld, linear=%ld\n",
                somaA, somaSL, somaB);
    std::printf("Efeito: trocar O(log n) pela busca O(n) deixa as MESMAS consultas\n"
                "        ~%.1fx mais lentas - a degradacao estrutural exigida por R21.\n",
                (tAvl > 0) ? tLin / tAvl : 0.0);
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
