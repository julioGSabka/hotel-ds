/* =============================================================
 *  console_dashboard.cpp - INTERFACE de monitoramento em tempo real.
 *
 *  Decisao de projeto (revisada): em vez de Dear ImGui + SDL2, a
 *  interface e um PAINEL DE CONSOLE com cores ANSI. Motivos:
 *   - zero dependencias externas (compila com o mesmo toolchain do
 *     resto do projeto; nada de instalar SDL2);
 *   - roda em qualquer terminal, facil de apresentar ao vivo e de
 *     capturar em print para o relatorio;
 *   - mantem o foco no que importa para a disciplina: VISUALIZAR o
 *     fluxo continuo de tarefas e o estado das estruturas, nao fazer
 *     uma engine grafica.
 *
 *  O painel dirige a propria simulacao por eventos discretos, mas
 *  PACEADA ao tempo real (com velocidade ajustavel - o equivalente ao
 *  "slider de velocidade" previsto), mostrando a cada quadro:
 *   - relogio virtual (dia/hora) e progresso;
 *   - por departamento: fila de pendentes (heap), barra, prioridade do
 *     topo, e funcionarios livres/ocupados;
 *   - contadores globais (chegadas, conclusoes, filhas, descartes).
 *
 *  Modos (argumentos):
 *    dashboard                      interativo, tempo real
 *      teclas: ESPACO=pausa  +/-=velocidade  q=sair
 *    dashboard --fast               roda ate o fim sem pausar (verificacao)
 *    dashboard --snapshot <dia>     avanca ate o dia e imprime 1 quadro
 *    dashboard --plain              desliga cores/ANSI (saida limpa)
 *    (o 1o argumento que nao comeca com '--' e tratado como caminho do .cfg)
 * ============================================================= */

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <queue>
#include <cmath>
#include <thread>
#include <chrono>

#include "../engine/config_loader.hpp"
#include "../engine/data_generator.hpp"
#include "../engine/assignment_engine.hpp"

extern "C" {
#include "../core/common.h"
#include "../core/task.h"
#include "../core/hash_table.h"
}

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#endif

/* Liga/desliga emissao de codigos ANSI (cores e limpeza de tela). */
static bool g_ansi = true;

/* ---------- utilidades de terminal ---------- */
static void habilitaAnsiWindows() {
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD m = 0;
    if (GetConsoleMode(h, &m)) {
        SetConsoleMode(h, m | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

/* Le uma tecla sem bloquear; 0 se nenhuma. So no modo interativo. */
static int leTecla() {
#ifdef _WIN32
    if (_kbhit()) return _getch();
    return 0;
#else
    return 0;
#endif
}

static std::string cor(const char* codigo) {
    return g_ansi ? std::string("\033[") + codigo + "m" : std::string();
}
static std::string limpaTela() {
    return g_ansi ? std::string("\033[2J\033[H") : std::string("\n");
}

/* Barra de '#' proporcional a 'valor' (saturando em 'maxChars'). */
static std::string barra(int valor, int maxChars) {
    int n = valor;
    if (n > maxChars) n = maxChars;
    if (n < 0) n = 0;
    return std::string((size_t)n, '#');
}

/* ---------- estado da simulacao paceada ---------- */
struct Evento { double time; int id; };
struct EventoCmp {
    bool operator()(const Evento& a, const Evento& b) const { return a.time > b.time; }
};

int main(int argc, char** argv) {
    /* ---- argumentos ---- */
    std::string cfgPath = "config/hotel_config.cfg";
    bool fast = false;
    bool snapshot = false;
    double snapshotDay = 15.0;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--fast") fast = true;
        else if (a == "--plain") g_ansi = false;
        else if (a == "--snapshot") {
            snapshot = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') snapshotDay = std::atof(argv[++i]);
        } else if (a.rfind("--", 0) == 0) {
            /* flag desconhecida: ignora */
        } else {
            cfgPath = a;
        }
    }
    bool interativo = !fast && !snapshot;

    if (g_ansi) habilitaAnsiWindows();

    /* ---- carga inicial ---- */
    ConfigLoader cfg;
    if (!cfg.load(cfgPath)) {
        std::printf("ERRO: nao consegui abrir o config '%s'.\n", cfgPath.c_str());
        return 1;
    }
    DataGenerator gen(cfg, 42);
    std::vector<Task*> arrivals = gen.generate();
    int original = (int)arrivals.size();
    AssignmentEngine engine(cfg, original, original * 3);

    std::priority_queue<Evento, std::vector<Evento>, EventoCmp> conclusoes;
    size_t arrivalIdx = 0;
    long   completed = 0;
    double vt = 0.0;                 /* tempo virtual (segundos) */
    double step = 3600.0;            /* segundos virtuais por quadro (1h) */
    double totalSeg = gen.totalSeconds();
    bool   paused = false;
    std::string ultimaAtividade = "iniciando...";

    auto designarEAgendar = [&](double agora) {
        std::vector<int> ids = engine.assignAll();
        for (int id : ids) {
            Task* t = (Task*)hash_table_get(engine.taskIndex(), id);
            if (t) conclusoes.push(Evento{agora + (double)t->exec_time_sec, id});
        }
    };

    /* Processa, em ordem cronologica, todas as chegadas e conclusoes
     * que acontecem ate o instante 'ate'. */
    auto processaAte = [&](double ate) {
        for (;;) {
            double nextArr = (arrivalIdx < arrivals.size())
                             ? arrivals[arrivalIdx]->created_at : 1e300;
            double nextComp = !conclusoes.empty() ? conclusoes.top().time : 1e300;
            double prox = (nextComp <= nextArr) ? nextComp : nextArr;
            if (prox > ate || prox >= 1e300) break;

            if (nextComp <= nextArr) {
                Evento ev = conclusoes.top(); conclusoes.pop();
                engine.completeTask(ev.id, ev.time);
                completed++;
                ultimaAtividade = "tarefa #" + std::to_string(ev.id) + " concluida";
                designarEAgendar(ev.time);
            } else {
                Task* a = arrivals[arrivalIdx++];
                engine.submitTask(a);
                ultimaAtividade = "tarefa #" + std::to_string(a->id) + " chegou ("
                                  + department_name(a->department) + ")";
                designarEAgendar(a->created_at);
            }
        }
    };

    /* --- Parte 1: cabecalho com dia/hora/progresso/velocidade --- */
    auto renderCabecalho = [&]() -> std::string {
        std::string s;
        double dia  = vt / 86400.0;
        double hora = std::fmod(vt / 3600.0, 24.0);
        bool drenando = (vt > totalSeg);
        double prog = (totalSeg > 0) ? 100.0 * vt / totalSeg : 0.0;
        if (prog > 100.0) prog = 100.0;

        s += cor("1;36");
        s += "============================================================\n";
        s += "  HOTEL - Painel de Simulacao em Tempo Real\n";
        s += "============================================================\n";
        s += cor("0");
        char buf[256];
        if (drenando) {
            std::snprintf(buf, sizeof(buf),
                          "  Dia %5.2f / 30   Progresso 100.0%%   "
                          "%s[drenando fila: %d pendentes]%s\n",
                          dia, cor("1;33").c_str(),
                          engine.totalPending(), cor("0").c_str());
        } else {
            std::snprintf(buf, sizeof(buf),
                          "  Dia %5.2f / 30   Hora %02d:%02d   Progresso %5.1f%%   %s\n",
                          dia, (int)hora, (int)(std::fmod(hora, 1.0) * 60),
                          prog, paused ? "[PAUSADO]" : "");
        }
        s += buf;
        std::snprintf(buf, sizeof(buf), "  Velocidade: %.2f h/quadro\n", step / 3600.0);
        s += buf;
        if (interativo) {
            s += cor("2");
            s += "  teclas: ESPACO=pausa  +/-=velocidade  q=sair\n";
            s += cor("0");
        }
        s += "\n";
        return s;
    };

    /* --- Parte 2: tabela por departamento com barra de carga --- */
    auto renderTabela = [&]() -> std::string {
        std::string s;
        s += cor("1");
        s += "  Departamento      Fila  Top   Func(livre/ocup)   Carga\n";
        s += cor("0");
        char buf[256];
        for (int d = 0; d < DEPT_COUNT; d++) {
            Department dep = (Department)d;
            int fila  = engine.pendingCount(dep);
            int top   = engine.topPendingPriority(dep);
            int total = engine.employeesInDept(dep);
            int livre = engine.freeEmployees(dep);
            int ocup  = total - livre;

            /* verde=vazia  amarelo=media  vermelho=cheia */
            const char* cfila = (fila == 0) ? "32" : (fila < 10 ? "33" : "31");
            /* verde se ha funcionario livre, vermelho se todos ocupados */
            const char* cfunc = (livre > 0) ? "32" : "31";
            char top_s[8];
            if (top >= 0) std::snprintf(top_s, sizeof(top_s), "P%d", top);
            else          std::snprintf(top_s, sizeof(top_s), " -");

            std::snprintf(buf, sizeof(buf), "  %-16s ", department_name(dep));
            s += buf;
            s += cor(cfila);
            std::snprintf(buf, sizeof(buf), "%5d", fila);
            s += buf;
            s += cor("0");
            std::snprintf(buf, sizeof(buf), "  %-4s ", top_s);
            s += buf;
            s += cor(cfunc);
            std::snprintf(buf, sizeof(buf), " %3d/%-3d", livre, ocup);
            s += buf;
            s += cor("0");
            s += "         ";
            s += cor(cfila);
            s += barra(fila, 24);
            s += cor("0");
            s += "\n";
        }
        return s;
    };

    /* --- Parte 3: contadores globais e ultima atividade --- */
    auto renderContadores = [&]() -> std::string {
        std::string s;
        s += "\n";
        s += cor("1");
        char buf[256];
        std::snprintf(buf, sizeof(buf),
                      "  Chegadas %ld/%d   Concluidas %ld   Filhas %d   "
                      "Descartadas %d   Pendentes %d\n",
                      (long)arrivalIdx, original, completed,
                      engine.spawnedCount(), engine.droppedByMemoryLimit(),
                      engine.totalPending());
        s += buf;
        s += cor("0");
        s += "  Ultima atividade: " + ultimaAtividade + "\n";
        return s;
    };

    /* Monta um quadro completo: cabecalho + tabela + contadores. */
    auto render = [&]() -> std::string {
        return limpaTela() + renderCabecalho() + renderTabela() + renderContadores();
    };

    /* ============ MODO SNAPSHOT: 1 quadro e sai ============ */
    if (snapshot) {
        double alvo = snapshotDay * 86400.0;
        if (alvo > totalSeg) alvo = totalSeg;
        vt = alvo;
        processaAte(vt);
        std::string quadro = render();
        std::fputs(quadro.c_str(), stdout);
        std::printf("\n(snapshot do dia %.1f)\n", snapshotDay);
        return 0;
    }

    /* ============ LOOP PRINCIPAL (interativo ou --fast) ============ */
    bool rodando = true;
    long quadro = 0;
    while (rodando) {
        if (interativo) {
            int k = leTecla();
            if (k == 'q' || k == 'Q') rodando = false;
            else if (k == ' ') paused = !paused;
            else if (k == '+' || k == '=') step *= 2.0;
            else if (k == '-' || k == '_') { step /= 2.0; if (step < 60.0) step = 60.0; }
        }

        if (!paused) {
            vt += step;
            /* Nao limita em totalSeg: continuamos avanando alem do dia 30
             * ate todas as tarefas pendentes serem concluidas. */
            processaAte(vt);
        }

        /* No modo --fast desenhamos so de vez em quando, para correr rapido. */
        if (interativo || (quadro % 24 == 0)) {
            std::string q = render();
            std::fputs(q.c_str(), stdout);
            std::fflush(stdout);
        }
        quadro++;

        /* condicao de fim: todas as chegadas submetidas, nenhuma conclusao
         * agendada E nenhuma tarefa ainda pendente no heap. */
        bool acabou = (arrivalIdx >= arrivals.size())
                      && conclusoes.empty()
                      && engine.totalPending() == 0;
        if (acabou) rodando = false;

        if (interativo) {
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
        }
    }

    /* quadro final */
    vt = totalSeg;
    std::string q = render();
    std::fputs(q.c_str(), stdout);
    std::printf("\n%sSimulacao concluida.%s\n", cor("1;32").c_str(), cor("0").c_str());
    return 0;
}
