@echo off
chcp 65001 > nul

:menu
cls
echo.
echo  ============================================================
echo   HOTEL - Sistema de Gestao de Tarefas Hoteleiras
echo  ============================================================
echo.
echo   1  Verificacao das estruturas  (38/38 checks)
echo   2  Simulacao completa          (30 dias + 3 analises)
echo   3  Dashboard ao vivo           (config padrao)
echo   4  Dashboard - estresse        (filas crescem rapidamente)
echo   5  Benchmarks de desempenho    (~30-60 s, gera charts/)
echo   6  Testes de restricao         (R2 R9 R12 R18 R21, gera charts/)
echo   0  Sair
echo.
set /p opcao="  Digite o numero e pressione Enter: "

if "%opcao%"=="1" goto core_demo
if "%opcao%"=="2" goto hotel_sim
if "%opcao%"=="3" goto dashboard_normal
if "%opcao%"=="4" goto dashboard_stress
if "%opcao%"=="5" goto benchmark
if "%opcao%"=="6" goto restriction
if "%opcao%"=="0" goto fim
echo.
echo  Opcao invalida. Tente novamente.
timeout /t 2 /nobreak > nul
goto menu

:core_demo
echo.
echo  --- Verificacao das 10 estruturas de dados ---
echo.
build\core_demo.exe
echo.
pause
goto menu

:hotel_sim
echo.
echo  --- Simulacao por eventos discretos (30 dias) ---
echo.
build\hotel_sim.exe
echo.
pause
goto menu

:dashboard_normal
echo.
echo  --- Dashboard ao vivo (config padrao) ---
echo  Controles: ESPACO=pausa  +/-=velocidade  q=sair
echo.
build\dashboard.exe
goto menu

:dashboard_stress
echo.
echo  --- Dashboard - config estresse (poucos funcionarios) ---
echo  Controles: ESPACO=pausa  +/-=velocidade  q=sair
echo.
build\dashboard.exe config\hotel_stress.cfg
goto menu

:benchmark
echo.
echo  --- Benchmarks de desempenho (5 rodadas por tamanho) ---
echo  Tamanhos: 1000 2000 4000 8000 16000 - pode demorar ~60 s
echo.
build\benchmark.exe
echo.
echo  CSV:     data\benchmark_results.csv
echo  Graficos: charts\bench_*.png
echo.
pause
goto menu

:restriction
echo.
echo  --- Testes de restricao (R2 R9 R12 R18 R21) ---
echo  R12 usa sleep real de 30 ms/conclusao - pode demorar ~60 s
echo.
build\restriction_tests.exe
echo.
echo  Graficos: charts\rest_*.png
echo.
pause
goto menu

:fim
echo.
echo  Ate logo.
echo.
