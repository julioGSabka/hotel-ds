@echo off
chcp 65001 > nul
echo.
echo  ============================================================
echo   HOTEL - Sistema de Gestao de Tarefas Hoteleiras
echo  ============================================================
echo.
echo  Escolha o que deseja rodar:
echo.
echo   1  Dashboard ao vivo (demo de apresentacao)
echo   2  Dashboard - config estresse (filas crescem)
echo   3  Simulacao completa com analises
echo   4  Verificacao das estruturas (38 checks)
echo   5  Benchmarks de desempenho
echo   6  Testes de restricao
echo.
set /p opcao="  Digite o numero e pressione Enter: "

if "%opcao%"=="1" goto dashboard_normal
if "%opcao%"=="2" goto dashboard_stress
if "%opcao%"=="3" goto hotel_sim
if "%opcao%"=="4" goto core_demo
if "%opcao%"=="5" goto benchmark
if "%opcao%"=="6" goto restriction
echo  Opcao invalida.
goto fim

:dashboard_normal
echo.
echo  Iniciando dashboard (config padrao)...
echo  Controles: ESPACO=pausa  +/-=velocidade  q=sair
echo.
build\dashboard.exe
goto fim

:dashboard_stress
echo.
echo  Iniciando dashboard (config estresse - filas crescem)...
echo  Controles: ESPACO=pausa  +/-=velocidade  q=sair
echo.
build\dashboard.exe config\hotel_stress.cfg
goto fim

:hotel_sim
echo.
build\hotel_sim.exe
goto fim

:core_demo
echo.
build\core_demo.exe
goto fim

:benchmark
echo.
echo  Rodando benchmarks (pode demorar ~30 segundos)...
build\benchmark.exe
echo.
echo  Resultados gravados em: data\benchmark_results.csv
goto fim

:restriction
echo.
build\restriction_tests.exe
goto fim

:fim
echo.
pause
