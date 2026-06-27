/* =============================================================
 *  console_dashboard.cpp - dashboard com FTXUI.
 *
 *  A logica de simulacao (processaAte, designarEAgendar) e identica
 *  a versao anterior. O que mudou e a camada de renderizacao: em vez
 *  de sequencias ANSI escritas manualmente, usamos componentes FTXUI
 *  (gauge, vbox, hbox, color) que sao declarativos e portaveis.
 *
 *  A simulacao roda em thread separada e envia Event::Custom para
 *  redesenhar o painel a cada passo. O thread principal fica no
 *  loop de eventos do FTXUI, que cuida de input e redesenho.
 *
 *  Argumentos:
 *    [cfg]           caminho para o .cfg (padrao: config/hotel_config.cfg)
 *    --fast          roda ate o fim sem UI, imprime totais
 *    --snapshot <n>  imprime tabela de estado do dia n e sai (texto puro)
 *
 *  Teclas: ESPACO=pausa  +/-=velocidade  q=sair
 * ============================================================= */

#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <string>
#include <vector>
#include <queue>
#include <cmath>
#include <cstdio>

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

#include "../engine/config_loader.hpp"
#include "../engine/data_generator.hpp"
#include "../engine/assignment_engine.hpp"

extern "C" {
#include "../core/common.h"
#include "../core/task.h"
#include "../core/hash_table.h"
}

namespace ftx = ftxui; /* alias para nao colidir com nosso 'Task' do core */

struct Evento { double time; int id; };
struct EventoCmp {
    bool operator()(const Evento& a, const Evento& b) const { return a.time > b.time; }
};

int main(int argc, char** argv) {
    std::string cfgPath = "config/hotel_config.cfg";
    bool fast = false, snapshot = false;
    double snapshotDay = 15.0;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--fast") fast = true;
        else if (a == "--snapshot") {
            snapshot = true;
            if (i + 1 < argc) snapshotDay = std::atof(argv[++i]);
        } else if (a[0] != '-') cfgPath = a;
    }

    ConfigLoader cfg;
    if (!cfg.load(cfgPath)) {
        std::printf("ERRO: nao consegui abrir '%s'.\n", cfgPath.c_str());
        return 1;
    }

    DataGenerator gen(cfg, 42);
    std::vector<Task*> arrivals = gen.generate();
    int    original  = (int)arrivals.size();
    double totalSeg  = gen.totalSeconds();

    AssignmentEngine engine(cfg, original, original * 3);
    std::priority_queue<Evento, std::vector<Evento>, EventoCmp> conclusoes;

    size_t arrivalIdx = 0;
    long   completed  = 0;
    double vt         = 0.0;
    double step       = 3600.0;
    bool   paused     = false;
    std::string ultimaAtividade = "iniciando...";
    std::mutex  mtx;

    auto designarEAgendar = [&](double agora) {
        for (int id : engine.assignAll()) {
            Task* t = (Task*)hash_table_get(engine.taskIndex(), id);
            if (t) conclusoes.push(Evento{agora + (double)t->exec_time_sec, id});
        }
    };

    auto processaAte = [&](double ate) {
        for (;;) {
            double nextArr  = arrivalIdx < arrivals.size()
                              ? arrivals[arrivalIdx]->created_at : 1e300;
            double nextComp = !conclusoes.empty() ? conclusoes.top().time : 1e300;
            double prox = std::min(nextArr, nextComp);
            if (prox > ate || prox >= 1e300) break;
            if (nextComp <= nextArr) {
                Evento ev = conclusoes.top(); conclusoes.pop();
                engine.completeTask(ev.id, ev.time);
                completed++;
                ultimaAtividade = "concluida #" + std::to_string(ev.id);
                designarEAgendar(ev.time);
            } else {
                Task* a = arrivals[arrivalIdx++];
                engine.submitTask(a);
                ultimaAtividade = "chegou #" + std::to_string(a->id)
                                  + " (" + department_name(a->department) + ")";
                designarEAgendar(a->created_at);
            }
        }
    };

    /* ---- Modo snapshot: sem UI ---- */
    if (snapshot) {
        vt = std::min(snapshotDay * 86400.0, totalSeg);
        processaAte(vt);
        double dia  = vt / 86400.0;
        double hora = std::fmod(vt / 3600.0, 24.0);
        std::printf("========== SNAPSHOT - Dia %.2f  %02d:%02d ==========\n",
                    dia, (int)hora, (int)(std::fmod(hora, 1.0) * 60));
        std::printf("Chegadas processadas : %ld / %d\n", (long)arrivalIdx, original);
        std::printf("Tarefas concluidas   : %ld\n", completed);
        std::printf("Tarefas-filhas       : %d\n", engine.spawnedCount());
        std::printf("Fila pendente total  : %d\n", engine.totalPending());
        std::printf("\n%-16s %6s %5s %6s %6s\n",
                    "Departamento", "Fila", "Top", "Livre", "Ocup");
        std::printf("%-16s %6s %5s %6s %6s\n",
                    "------------", "----", "---", "-----", "----");
        for (int d = 0; d < DEPT_COUNT; d++) {
            Department dep = (Department)d;
            int fila  = engine.pendingCount(dep);
            int top   = engine.topPendingPriority(dep);
            int livre = engine.freeEmployees(dep);
            int ocup  = engine.employeesInDept(dep) - livre;
            char topStr[8];
            std::snprintf(topStr, sizeof(topStr), top >= 0 ? "P%d" : " -", top);
            std::printf("%-16s %6d %5s %6d %6d\n",
                        department_name(dep), fila, topStr, livre, ocup);
        }
        return 0;
    }

    /* ---- Modo --fast: sem UI ---- */
    if (fast) {
        while (true) {
            vt += step;
            processaAte(vt);
            if (arrivalIdx >= arrivals.size() && conclusoes.empty()
                && engine.totalPending() == 0) break;
        }
        std::printf("Concluidas: %ld  Filhas: %d\n", completed, engine.spawnedCount());
        return 0;
    }

    /* ---- Modo interativo com FTXUI ---- */
    auto screen = ftx::ScreenInteractive::Fullscreen();
    std::atomic<bool> rodando{true};

    /* Constroi o painel a partir do estado atual da simulacao. */
    auto buildUI = [&]() -> ftx::Element {
        std::lock_guard<std::mutex> lock(mtx);

        double dia  = vt / 86400.0;
        double hora = std::fmod(vt / 3600.0, 24.0);
        bool drenando = vt > totalSeg;
        double prog = std::min(100.0, 100.0 * vt / totalSeg);

        char headerBuf[128];
        std::snprintf(headerBuf, sizeof(headerBuf),
                      "Dia %5.2f / 30   %02d:%02d   Progresso %.1f%%   "
                      "Velocidade: %.1f h/quadro",
                      dia, (int)hora, (int)(std::fmod(hora, 1.0) * 60),
                      prog, step / 3600.0);

        ftx::Color statusColor = drenando ? ftx::Color::Yellow
                               : paused   ? ftx::Color::Red
                                          : ftx::Color::GreenLight;
        std::string statusStr = drenando ? "drenando fila..." : paused ? "[PAUSADO]" : "simulando";

        /* Uma linha por departamento. */
        std::vector<ftx::Element> rows;
        rows.push_back(ftx::hbox({
            ftx::text("Departamento") | ftx::size(ftx::WIDTH, ftx::EQUAL, 16) | ftx::bold,
            ftx::text("Fila")         | ftx::size(ftx::WIDTH, ftx::EQUAL, 6)  | ftx::bold,
            ftx::text("Top")          | ftx::size(ftx::WIDTH, ftx::EQUAL, 5)  | ftx::bold,
            ftx::text("Livre/Ocup")   | ftx::size(ftx::WIDTH, ftx::EQUAL, 11) | ftx::bold,
            ftx::text("Carga")        | ftx::bold,
        }));
        rows.push_back(ftx::separator());

        for (int d = 0; d < DEPT_COUNT; d++) {
            Department dep = (Department)d;
            int fila  = engine.pendingCount(dep);
            int top   = engine.topPendingPriority(dep);
            int livre = engine.freeEmployees(dep);
            int ocup  = engine.employeesInDept(dep) - livre;

            double pct     = std::min(1.0, fila / 30.0);
            ftx::Color cFila = pct > 0.7 ? ftx::Color::Red
                             : pct > 0.3 ? ftx::Color::Yellow : ftx::Color::Green;
            ftx::Color cFunc = livre > 0 ? ftx::Color::Green : ftx::Color::Red;

            char topStr[8], funcStr[12];
            std::snprintf(topStr,  sizeof(topStr),  top >= 0 ? "P%d" : " -", top);
            std::snprintf(funcStr, sizeof(funcStr),  "%d/%-d", livre, ocup);

            rows.push_back(ftx::hbox({
                ftx::text(department_name(dep))    | ftx::size(ftx::WIDTH, ftx::EQUAL, 16),
                ftx::text(std::to_string(fila))    | ftx::size(ftx::WIDTH, ftx::EQUAL, 6)  | ftx::color(cFila),
                ftx::text(topStr)                  | ftx::size(ftx::WIDTH, ftx::EQUAL, 5),
                ftx::text(funcStr)                 | ftx::size(ftx::WIDTH, ftx::EQUAL, 11) | ftx::color(cFunc),
                ftx::gauge((float)pct)             | ftx::size(ftx::WIDTH, ftx::EQUAL, 24) | ftx::color(cFila),
            }));
        }

        char contBuf[256];
        std::snprintf(contBuf, sizeof(contBuf),
                      "Chegadas %ld/%d   Concluidas %ld   Filhas %d   Pendentes %d",
                      (long)arrivalIdx, original, completed,
                      engine.spawnedCount(), engine.totalPending());

        return ftx::vbox({
            ftx::text("HOTEL - Painel de Simulacao") | ftx::bold | ftx::center,
            ftx::separator(),
            ftx::text(headerBuf) | ftx::center,
            ftx::text(statusStr) | ftx::center | ftx::color(statusColor),
            ftx::separator(),
            ftx::vbox(rows),
            ftx::separator(),
            ftx::text(contBuf) | ftx::bold,
            ftx::text("Ultima: " + ultimaAtividade) | ftx::dim,
            ftx::separator(),
            ftx::text("ESPACO=pausa   +/-=velocidade   q=sair") | ftx::dim | ftx::center,
        }) | ftx::border;
    };

    auto component = ftx::Renderer([&] { return buildUI(); });
    component = ftx::CatchEvent(component, [&](ftx::Event e) {
        if (e == ftx::Event::Character('q')) { screen.ExitLoopClosure()(); return true; }
        if (e == ftx::Event::Character(' '))               { paused = !paused;                  return true; }
        if (e == ftx::Event::Character('+') ||
            e == ftx::Event::Character('='))               { step *= 2.0;                        return true; }
        if (e == ftx::Event::Character('-') ||
            e == ftx::Event::Character('_'))               { step = std::max(60.0, step / 2.0); return true; }
        return false;
    });

    /* Thread de simulacao: avanca vt e notifica o FTXUI para redesenhar. */
    std::thread simThread([&] {
        while (rodando) {
            {
                std::lock_guard<std::mutex> lock(mtx);
                if (!paused) {
                    vt += step;
                    processaAte(vt);
                }
                if (arrivalIdx >= arrivals.size()
                    && conclusoes.empty()
                    && engine.totalPending() == 0) {
                    rodando = false;
                    screen.ExitLoopClosure()();
                }
            }
            screen.PostEvent(ftx::Event::Custom);
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
        }
    });

    screen.Loop(component);
    rodando = false;
    simThread.join();

    std::printf("\nSimulacao concluida. Concluidas: %ld  Filhas: %d\n",
                completed, engine.spawnedCount());
    return 0;
}
