# =============================================================
#  Sistema de Gestao de Tarefas Hoteleiras - build com CMake
#  Disciplina: Estrutura de Dados 2026
#
#  Estrutura de targets (ver Secao 11 do CONTEXTO_PROJETO.md):
#    - hotel_core    : biblioteca estatica C11   (src/core/*.c)
#    - hotel_engine  : biblioteca estatica C++17  (engine/analytics/benchmark)
#    - core_demo     : smoke test do nucleo C     (tests/core_demo.c)
#    - hotel_sim     : simulacao por eventos       (src/main.cpp)
#    - benchmark     : harness de benchmark        (benchmark_main.cpp)
#    - restriction_tests : os 5 testes de restricao
#    - hotel_dashboard   : GUI (atras da opcao BUILD_GUI, default OFF)
#
#  Uso tipico:
#    cmake -S . -B build
#    cmake --build build
#    ./build/core_demo  &&  ./build/hotel_sim
# =============================================================
cmake_minimum_required(VERSION 3.16)
project(hotel_ds_project LANGUAGES C CXX)

# ---- padroes de linguagem ----
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build padrao = Release (com otimizacao) se nada for informado.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "tipo de build" FORCE)
endif()

# ---- flags de aviso (mesmo rigor usado na validacao manual) ----
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# =============================================================
#  hotel_core - nucleo de estruturas de dados em C puro (C11)
# =============================================================
add_library(hotel_core STATIC
    src/core/common.c
    src/core/task.c
    src/core/employee.c
    src/core/heap.c
    src/core/hash_table.c
    src/core/cuckoo_hash.c
    src/core/avl_tree.c
    src/core/linear_index.c
    src/core/union_find.c
    src/core/naive_components.c
    src/core/kdtree.c
    src/core/bruteforce_nn.c
)
# Quem usa o core o inclui via caminho relativo "../core/...", entao basta
# expor a raiz src/ como diretorio de include publico.
target_include_directories(hotel_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
# A libm e necessaria para o kdtree/bruteforce (sqrt etc.) em sistemas Unix.
if(UNIX)
    target_link_libraries(hotel_core PUBLIC m)
endif()

# =============================================================
#  hotel_engine - camada de orquestracao em C++17.
#  Inclui SO os arquivos de implementacao (.cpp); os entry-points
#  (main.cpp, benchmark_main.cpp, restriction_tests.cpp) viram
#  executaveis separados, nao entram na biblioteca.
#  Os modulos header-only (simulation_clock, spawn_rules,
#  trend_forecaster, restriction_scenarios) nao precisam ser listados.
# =============================================================
add_library(hotel_engine STATIC
    src/engine/config_loader.cpp
    src/engine/data_generator.cpp
    src/engine/assignment_engine.cpp
    src/engine/data_treatment.cpp
    src/analytics/statistics.cpp
    src/analytics/outlier_detector.cpp
    src/benchmark/benchmark_runner.cpp
)
target_include_directories(hotel_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(hotel_engine PUBLIC hotel_core)

# ---- helper: link estatico da runtime C++ no MinGW/GCC ----
# Evita o SIGSEGV por ABI quando o loader do Windows acha um
# libstdc++-6.dll incompativel (ex.: o do Git Bash) antes do correto.
function(hotel_static_link target)
    if(MINGW OR (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND WIN32))
        target_link_options(${target} PRIVATE
            -static -static-libgcc -static-libstdc++)
    endif()
endfunction()

# =============================================================
#  Executaveis
# =============================================================
add_executable(core_demo tests/core_demo.c)
target_link_libraries(core_demo PRIVATE hotel_core)

add_executable(hotel_sim src/main.cpp)
target_link_libraries(hotel_sim PRIVATE hotel_engine)
hotel_static_link(hotel_sim)

add_executable(benchmark src/benchmark/benchmark_main.cpp)
target_link_libraries(benchmark PRIVATE hotel_engine)
hotel_static_link(benchmark)

add_executable(restriction_tests src/benchmark/restriction_tests.cpp)
target_link_libraries(restriction_tests PRIVATE hotel_engine)
hotel_static_link(restriction_tests)

# =============================================================
#  dashboard - INTERFACE de monitoramento em tempo real.
#  Decisao de projeto: um painel de CONSOLE (cores ANSI), sem nenhuma
#  dependencia grafica externa (nada de SDL2/ImGui). Compila como um
#  executavel comum, ligando a mesma camada de orquestracao.
# =============================================================
add_executable(dashboard src/gui/console_dashboard.cpp)
target_link_libraries(dashboard PRIVATE hotel_engine)
hotel_static_link(dashboard)

# ---- resumo no fim da configuracao ----
message(STATUS "hotel_ds_project configurado (build: ${CMAKE_BUILD_TYPE}).")
message(STATUS "Targets: core_demo, hotel_sim, benchmark, restriction_tests, dashboard")
