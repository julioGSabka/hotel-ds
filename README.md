# Sistema de Gestão de Tarefas Hoteleiras

Trabalho individual de **Estrutura de Dados (2026)**. Simula o fluxo contínuo de tarefas
de um hotel (limpeza, manutenção, garagem, lavanderia, serviço de quarto, cozinha),
designando-as a funcionários por prioridade, gerando tarefas-filhas em cadeia e medindo
o desempenho de **10 estruturas de dados** sob condições de restrição.

> O documento [`CONTEXTO_PROJETO.md`](CONTEXTO_PROJETO.md) traz todas as decisões de
> arquitetura e a justificativa de cada estrutura. **Leia-o antes de mexer no código.**

---

## Arquitetura em duas camadas

| Camada | Linguagem | Pasta | Responsabilidade |
|---|---|---|---|
| Núcleo | **C11 puro** | [`src/core/`](src/core/) | As 10 estruturas de dados + baselines ingênuos |
| Orquestração | **C++17** | [`src/engine/`](src/engine/), [`src/analytics/`](src/analytics/), [`src/benchmark/`](src/benchmark/) | Geração de dados, simulação, análises, benchmark, gráficos |

A ligação C/C++ é feita por `extern "C"` nos headers do núcleo — arquivos `.cpp`
incluem os `.h` de `src/core/` diretamente, sem wrapper. **A lógica das estruturas
nunca é duplicada em C++.**

---

## As 10 estruturas e seus 4 pares de benchmark

O benchmark compara estruturas que resolvem **o mesmo problema** — comparar
estruturas de finalidades diferentes é metodologicamente inválido e foi evitado.
O Heap binário está presente no núcleo (e no `core_demo`), mas não integra nenhum
par de benchmark pois não há baseline de complexidade comparável de forma justa.

| Par | Estrutura avançada | Baseline / comparação | Finalidade |
|---|---|---|---|
| `lookup` | **Cuckoo Hashing** | Hash Table (encadeamento) | Busca O(1) por id de tarefa |
| `range` | **AVL Tree** + **Skip List** | Índice linear | Range query ordenada por (depto, prioridade) |
| `connectivity` | **Union-Find (DSU)** | BFS ingênuo | Lineage de tarefas-pai → tarefa-filha |
| `nearest` | **KD-Tree** | Força bruta | Vizinho mais próximo 2D (tempo × prioridade) |

**Estruturas da ementa:** Heap, AVL Tree, Hash Table (3 de 3).  
**Fora da ementa:** Cuckoo Hashing, Skip List, Union-Find, KD-Tree (escolhidas da lista
do enunciado).

O par `range` tem três competidores: AVL Tree (O(log n + k) determinístico), Skip List
(O(log n + k) esperado probabilístico — ideia base completamente diferente da AVL) e
Índice Linear (O(n) — baseline da restrição R21).

---

## Como compilar

**Requisitos:** GCC/MinGW com C11 + C++17 (testado com MSYS2 UCRT64, GCC 15.2),
FTXUI instalada (para o dashboard), gnuplot no PATH (para geração de gráficos).

Veja [`INSTALACAO.md`](INSTALACAO.md) para o passo a passo completo.

```bash
bash build.sh
```

Gera em `build/`: `core_demo.exe`, `hotel_sim.exe`, `benchmark.exe`,
`restriction_tests.exe`, `dashboard.exe`.

---

## Como rodar

Rode **a partir da raiz do projeto** (os binários procuram `config/hotel_config.cfg`):

```bash
./build/core_demo.exe            # smoke test das 10 estruturas → deve imprimir 38/38
./build/hotel_sim.exe            # simulação de 30 dias + as 3 operações analíticas
./build/benchmark.exe            # curvas de escalabilidade → data/ e charts/
./build/restriction_tests.exe    # os 5 testes de restrição → charts/
./build/dashboard.exe            # painel de monitoramento em tempo real (q = sair)
```

Todos aceitam um caminho de config alternativo como 1º argumento:
```bash
./build/hotel_sim.exe config/hotel_stress.cfg
```

### Dashboard

Painel de **console em tempo real** (FTXUI) com fila de pendentes por departamento,
prioridade do topo do heap, funcionários livres/ocupados e contadores globais.

```bash
./build/dashboard.exe                             # q=sair  ESPAÇO=pausa  +/-=velocidade
./build/dashboard.exe config/hotel_stress.cfg     # poucos funcionários → filas crescem
./build/dashboard.exe --snapshot 15               # imprime o quadro do dia 15 (para relatório)
./build/dashboard.exe --fast                      # roda até o fim sem interação
```

> Requer terminal com suporte ANSI (Windows Terminal, terminal do VS Code). Não funciona
> no `cmd.exe` padrão.

### Gráficos gerados

`benchmark.exe` e `restriction_tests.exe` chamam **gnuplot** ao final e gravam PNGs em
`charts/`:

| Arquivo | Conteúdo |
|---|---|
| `bench_<par>_tempo.png` | Insert + query + remove (ms × n) — todas as estruturas do par |
| `bench_<par>_us_op.png` | µs/op medido vs curva teórica de referência (log-scale) |
| `bench_memoria.png` | Uso de memória estimado de todas as estruturas no maior n |
| `bench_colisoes.png` | Colisões por item inserido: chaining/n (hash_table) vs kicks/n (cuckoo) — eixo único |
| `rest_r2.png` … `rest_r21.png` | Gráficos de cada teste de restrição |

Instale gnuplot se ainda não tiver: `pacman -S mingw-w64-ucrt-x86_64-gnuplot`.

---

## O que cada executável demonstra

- **`core_demo`** — 38 verificações diretas sobre as 10 estruturas e a consistência
  entre cada avançada e seu baseline (inserção, remoção, busca, range query, lineage,
  vizinho próximo).

- **`hotel_sim`** — simulação por **eventos discretos**: gera ~18 000 tarefas
  (Poisson/Gamma/categórica), faz o replay cronológico, designa funcionários, gera
  tarefas-filhas e imprime as **3 operações analíticas**:
  1. Estatística por departamento (média, desvio, moda de prioridade)
  2. Previsão de chegadas (média móvel de 7 dias)
  3. Detecção de outliers por k-NN no índice 2D (tempo × prioridade)

- **`benchmark`** — mede insert, query e remove dos pares comparáveis em
  n = 1 000 … 16 000, grava `data/benchmark_results.csv` e chama gnuplot para os
  gráficos em `charts/`. Métricas: tempo (ms), µs/op, memória estimada (KB), taxa de
  colisões, complexidade assintótica real vs teórica.

- **`restriction_tests`** — 1 teste por categoria de restrição:
  - **R2 Memória** — teto da fila de pendentes por depto; mede tempo de espera na fila de overflow
  - **R9 Processamento** — multiplicador de carga no horário de pico; mede pico de fila
  - **R12 Latência** — atraso artificial de persistência aplicado após cada conclusão de tarefa (simula gravação em BD lento)
  - **R18 Dados** — ~10 % de registros corrompidos + 3 estratégias de tratamento (DISCARD, QUARANTINE, CORRECT)
  - **R21 Algorítmica** — compara AVL, Skip List e índice linear para a mesma carga de range queries

- **`dashboard`** — interface de monitoramento em tempo real no console (ver acima).

---

## Configuração

Tudo ajustável em [`config/hotel_config.cfg`](config/hotel_config.cfg) (formato
`chave = valor`, sem recompilar): número de funcionários por departamento, probabilidades
da cadeia de tarefas-filhas, tamanho do dataset e parâmetros das 5 restrições.

O arquivo [`config/hotel_stress.cfg`](config/hotel_stress.cfg) usa poucos funcionários —
ideal para demonstrar filas crescentes no dashboard.

---

## Estrutura de pastas

```
config/             hotel_config.cfg, hotel_stress.cfg     configurações editáveis
data/               benchmark_results.csv                  saída do benchmark (CSV)
charts/             *.png                                  gráficos gerados por gnuplot
docs/               guia_estruturas_restricoes.md          referência técnica extra
src/core/           .c / .h                                núcleo C11 (10 estruturas)
src/engine/         config_loader, data_generator,
                    assignment_engine, data_treatment       orquestração C++
src/analytics/      statistics, outlier_detector           análises estatísticas
src/benchmark/      benchmark_runner, chart_generator,
                    restriction_tests, benchmark_main       harness de benchmark
src/gui/            console_dashboard.cpp                  painel em tempo real (FTXUI)
tests/              core_demo.c                            smoke test do núcleo
build.sh                                                   script de compilação
```

---

## Uso de IA generativa

Conforme o enunciado, o apoio de IA limitou-se à **codificação**; o relatório técnico
é escrito sem IA. Os prompts e o link das conversas estão registrados em
`CONTEXTO_PROJETO.md`, Seção 14.
