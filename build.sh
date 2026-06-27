#!/usr/bin/env bash
# =============================================================
#  build.sh - compila o projeto (C11 + C++17) sem depender de CMake.
#
#  Gera em build/:
#    core_demo.exe        smoke test das 10 estruturas (38/38 checks)
#    hotel_sim.exe        simulacao por eventos discretos
#    benchmark.exe        curvas de escalabilidade -> data/ e charts/
#    restriction_tests.exe  5 testes de restricao -> charts/
#    dashboard.exe        painel em tempo real (requer FTXUI)
#
#  Dependencias (MSYS2 UCRT64):
#    pacman -S mingw-w64-ucrt-x86_64-gcc
#    pacman -S mingw-w64-ucrt-x86_64-ftxui      # dashboard
#    pacman -S mingw-w64-ucrt-x86_64-gnuplot    # graficos em runtime
#
#  IMPORTANTE (Windows/MSYS2): a camada C++ e linkada de forma ESTATICA
#  (-static-libstdc++) para evitar conflito com libstdc++-6.dll do Git Bash.
#  benchmark e restriction_tests omitem -static total porque usam popen()
#  para chamar gnuplot (que requer a CRT dinamica do Windows).
#
#  Uso:  bash build.sh        (a partir da raiz do projeto)
# =============================================================
set -e
cd "$(dirname "$0")"
mkdir -p build

CFLAGS="-std=c11 -Wall -Wextra -O2"
CXXFLAGS="-std=c++17 -Wall -Wextra -O2 -I src"

CORE_SRC="src/core/common.c src/core/task.c src/core/employee.c src/core/heap.c \
  src/core/hash_table.c src/core/cuckoo_hash.c src/core/avl_tree.c \
  src/core/skip_list.c src/core/linear_index.c src/core/union_find.c \
  src/core/naive_components.c src/core/kdtree.c src/core/bruteforce_nn.c"

echo ">> compilando objetos do nucleo C..."
# shellcheck disable=SC2086
gcc $CFLAGS -c $CORE_SRC
mv ./*.o build/

echo ">> smoke test do nucleo (core_demo)..."
# shellcheck disable=SC2086
gcc $CFLAGS build/*.o tests/core_demo.c -o build/core_demo.exe -lm

echo ">> simulacao (hotel_sim)..."
# shellcheck disable=SC2086
g++ $CXXFLAGS -static -static-libgcc -static-libstdc++ \
  src/main.cpp \
  src/engine/config_loader.cpp src/engine/data_generator.cpp \
  src/engine/assignment_engine.cpp \
  src/analytics/statistics.cpp src/analytics/outlier_detector.cpp \
  build/*.o -o build/hotel_sim.exe -lm

echo ">> benchmark (benchmark)..."
# shellcheck disable=SC2086
g++ $CXXFLAGS -static-libgcc -static-libstdc++ \
  src/benchmark/benchmark_main.cpp src/benchmark/benchmark_runner.cpp \
  src/benchmark/chart_generator.cpp \
  src/engine/config_loader.cpp \
  build/*.o -o build/benchmark.exe -lm

echo ">> testes de restricao (restriction_tests)..."
# shellcheck disable=SC2086
g++ $CXXFLAGS -static-libgcc -static-libstdc++ \
  src/benchmark/restriction_tests.cpp \
  src/benchmark/chart_generator.cpp \
  src/engine/config_loader.cpp src/engine/data_generator.cpp \
  src/engine/assignment_engine.cpp src/engine/data_treatment.cpp \
  build/*.o -o build/restriction_tests.exe -lm

echo ">> dashboard (FTXUI)..."
# shellcheck disable=SC2086
# FTXUI usa pthreads; usamos -static-libgcc/-libstdc++ mas nao -static total
g++ $CXXFLAGS -static-libgcc -static-libstdc++ \
  src/gui/console_dashboard.cpp \
  src/engine/config_loader.cpp src/engine/data_generator.cpp \
  src/engine/assignment_engine.cpp \
  build/*.o -o build/dashboard.exe \
  -lftxui-component -lftxui-dom -lftxui-screen -lm

echo ">> OK. Binarios em build/. Rode:"
echo "     ./build/core_demo.exe                    # smoke test do nucleo"
echo "     ./build/hotel_sim.exe                    # simulacao (a partir da raiz)"
echo "     ./build/benchmark.exe                    # benchmarks -> data/benchmark_results.csv"
echo "     ./build/restriction_tests.exe            # os 5 testes de restricao"
echo "     ./build/dashboard.exe                    # painel em tempo real (q=sair)"
