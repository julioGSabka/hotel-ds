# Contexto do Projeto — Sistema de Gestão de Tarefas Hoteleiras

> **Uso:** Leia este arquivo no início de uma nova sessão para retomar o projeto sem perder contexto.
> Último commit documentado: `3ffd5b2` — 28/06/2026.

---

## 1. Visão Geral

Projeto C11 + C++17 que simula a gestão de tarefas de um hotel (limpeza, manutenção, garagem, lavanderia, serviço de quarto, cozinha). É uma demonstração prática de **10 estruturas de dados** implementadas do zero em C puro, orquestradas por uma camada C++ que roda uma simulação por eventos discretos.

**Contexto acadêmico:** trabalho de Programação Orientada a Objeto, com requisitos específicos de:
- N estruturas implementadas manualmente (sem STL para as estruturas do núcleo)
- 5 pares comparáveis (estrutura avançada vs. baseline ingênuo)
- 5 testes em condições de restrição (R2, R9, R12, R18, R21)
- 3 operações analíticas no final da simulação
- Dashboard com FTXUI
- Geração de gráficos via gnuplot

**Plataforma:** Windows 11 + MSYS2 UCRT64. Compilação via `bash build.sh` (sem CMake).

---

## 2. Estrutura de Arquivos

```
juliesd/
├── build.sh                   # script principal de compilação
├── config/
│   ├── hotel_config.cfg       # configuração padrão (18000 tarefas, 30 dias)
│   └── hotel_stress.cfg       # carga alta
├── src/
│   ├── core/                  # 10 estruturas em C11 puro
│   │   ├── common.{c,h}       # enum Department (6 deptos + DEPT_COUNT)
│   │   ├── task.{c,h}         # struct Task (unidade central de dados)
│   │   ├── employee.{c,h}     # struct Employee
│   │   ├── heap.{c,h}         # max-heap por prioridade (findmax)
│   │   ├── hash_table.{c,h}   # hash table encadeamento (lookup)
│   │   ├── cuckoo_hash.{c,h}  # cuckoo hashing (lookup avançado)
│   │   ├── avl_tree.{c,h}     # AVL tree (range query)
│   │   ├── skip_list.{c,h}    # Skip List (range query — 3ª estrutura)
│   │   ├── linear_index.{c,h} # índice linear ingênuo (baseline R21)
│   │   ├── union_find.{c,h}   # Union-Find com path compression (lineage)
│   │   ├── naive_components.{c,h} # BFS ingênuo (baseline connectivity)
│   │   ├── kdtree.{c,h}       # KD-Tree 2D (nearest neighbor)
│   │   └── bruteforce_nn.{c,h}# força bruta O(n) (baseline nearest)
│   ├── engine/
│   │   ├── assignment_engine.{cpp,hpp}  # ORQUESTRADOR — única dona das Task*
│   │   ├── config_loader.{cpp,hpp}      # parser do .cfg
│   │   ├── data_generator.{cpp,hpp}     # gerador sintético (Poisson + Uniform)
│   │   ├── data_treatment.{cpp,hpp}     # estratégias R18: DISCARD/QUARANTINE/CORRECT
│   │   ├── simulation_clock.hpp         # relógio virtual
│   │   └── spawn_rules.hpp              # regras de geração de tarefas-filhas
│   ├── analytics/
│   │   ├── statistics.{cpp,hpp}         # stats por departamento
│   │   ├── trend_forecaster.hpp         # média móvel por balde de 1h
│   │   └── outlier_detector.{cpp,hpp}   # z-score dual (local + global)
│   ├── benchmark/
│   │   ├── benchmark_main.cpp           # entry point de benchmark.exe
│   │   ├── benchmark_runner.{cpp,hpp}   # harness dos 5 pares
│   │   ├── chart_generator.{cpp,hpp}    # geração de PNGs via gnuplot
│   │   ├── restriction_scenarios.hpp    # parâmetros das restrições
│   │   └── restriction_tests.cpp        # entry point de restriction_tests.exe
│   ├── gui/
│   │   └── console_dashboard.cpp        # dashboard FTXUI (entry point dashboard.exe)
│   └── main.cpp                         # entry point hotel_sim.exe
├── tests/
│   └── core_demo.c            # smoke test do núcleo (45/45 checks)
├── charts/                    # PNGs gerados pelo gnuplot (gitignored exceto .gitkeep)
├── README.md
├── INSTALACAO.md
└── CONTEXTO_PROJETO.md        # documento original do enunciado/contexto
```

---

## 3. As 10 Estruturas de Dados

### Organizadas por par comparável

| Par | Finalidade | Estrutura avançada | Baseline ingênuo | Complexidade |
|-----|-----------|-------------------|-----------------|-------------|
| **findmax** | extrair tarefa mais urgente | `Heap` (max-heap) | varredura linear | O(log n) vs O(n) |
| **lookup** | buscar tarefa por id | `HashTable` (encadeamento) | — | O(1) amortizado |
| **lookup** | buscar tarefa por id | `CuckooHash` (cuckoo) | — | O(1) pior caso |
| **range** | range query (depto + prioridade) | `AVLTree` | `LinearIndex` | O(log n + k) vs O(n) |
| **range** | range query (depto + prioridade) | `SkipList` | — | O(log n) esperado |
| **connectivity** | tarefas na mesma família? | `UnionFind` | `NaiveComponents` (BFS) | O(α) vs O(V+E) |
| **nearest** | tarefa mais parecida | `KDTree` (2D) | `BruteForceNN` | O(log n) vs O(n) |

**Nota:** HashTable e CuckooHash são o par do benchmark `lookup` (ambas avançadas, estratégias diferentes). AVL, SkipList e LinearIndex são as 3 do par `range`.

### Detalhes da Skip List (adicionada recentemente)

- Implementada em `src/core/skip_list.{c,h}` — C99, flexible array member
- PRNG interno: LCG simples (não usa rand() global)
- Máximo 16 níveis, p=0.5
- **Chave composta idêntica à AVL:** `departamento ASC → prioridade ASC → created_at ASC → id ASC`
- Referência real: Redis usa Skip List nos Sorted Sets (ZSET)
- API:
  ```c
  SkipList* skiplist_create(void);
  void      skiplist_destroy(SkipList* sl);
  void      skiplist_insert(SkipList* sl, Task* task);
  int       skiplist_remove(SkipList* sl, Department dept, int priority,
                            double created_at, int id);  // retorna 1 se removeu
  int       skiplist_size(const SkipList* sl);
  int       skiplist_levels(const SkipList* sl);  // maior nível em uso
  int       skiplist_range_query(const SkipList* sl, Department dept,
                                 int pmin, int pmax, Task** out, int max_out);
  ```

---

## 4. struct Task — Unidade Central

```c
typedef struct Task {
    int        id;             // identificador único
    Department department;     // departamento (enum, 0..5)
    int        employee_id;    // funcionário designado; -1 = não designada
    int        priority;       // 1..5 (5 = mais urgente)
    int        exec_time_sec;  // tempo estimado de execução em segundos
    double     created_at;     // instante de chegada (segundos simulados)
    int        corrupted;      // flag 0/1 — dado corrompido (R18)
    int        parent_id;      // id da tarefa que gerou esta; -1 = raiz
} Task;
```

**Regra de ouro:** as estruturas do núcleo C armazenam apenas `Task*`, **nunca cópias e nunca a posse**. A única dona da memória é a camada C++ (`AssignmentEngine::owned_`).

### Departamentos

```c
typedef enum {
    DEPT_LIMPEZA = 0,    // 15 funcionários
    DEPT_MANUTENCAO,     // 8
    DEPT_GARAGEM,        // 5
    DEPT_LAVANDERIA,     // 6
    DEPT_SERVICO_QUARTO, // 10
    DEPT_COZINHA,        // 12
    DEPT_COUNT           // 6 (sentinela)
} Department;
```

---

## 5. Geração de Dados Sintéticos

`DataGenerator` (em `src/engine/data_generator.cpp`):
- **Chegadas:** processo de Poisson — tempos entre chegadas ~ Exponencial(λ), λ = total_tasks / total_seconds
- **Departamento:** distribuição discreta ponderada pelo número de funcionários
- **Prioridade 1..5:** distribuição discreta com mais massa no meio `{10, 20, 40, 20, 10}`
- **Tempo de execução:** Uniforme[60, 480] segundos (1 a 8 minutos)
- **Corrupção:** Bernoulli(corruption_rate) — ativa com `inject_corruption = true`
  - corrompida: `priority = 0`, `exec_time_sec = -1`, `corrupted = 1`

Dataset padrão: **18 000 tarefas** em **30 dias simulados** → ~54 000 tarefas totais (com filhas).

### Regras de tarefas-filhas (SpawnRules)

Quando uma tarefa é concluída, pode gerar tarefas-filhas em outros departamentos:
```
servico_quarto → lavanderia:0.90, cozinha:0.40, limpeza:0.20, manutencao:0.05
lavanderia     → servico_quarto:0.80
cozinha        → servico_quarto:0.70, limpeza:0.10
manutencao     → limpeza:0.40, lavanderia:0.15
garagem        → manutencao:0.10
limpeza        → (nenhum)
```

---

## 6. AssignmentEngine — Orquestrador

Arquivo: `src/engine/assignment_engine.hpp` / `.cpp`

Mantém simultaneamente **todas as 10 estruturas**:
- 1 `Heap` por departamento (6 heaps) — fila de pendentes, ordenada por prioridade
- 1 `HashTable` — índice id → Task* (O(1) lookup)
- 1 `CuckooHash` — índice paralelo para benchmark
- 1 `AVLTree` — índice ordenado para range query (padrão do R21)
- 1 `SkipList` — 3ª opção para range query
- 1 `LinearIndex` — baseline ingênuo para R21
- 1 `UnionFind` — lineage (pai → filha)
- 1 `NaiveComponents` — baseline BFS do Union-Find
- 1 `KDTree` — índice 2D histórico (exec_time, priority)
- 1 `BruteForceNN` — baseline O(n) do KD-Tree

### Ciclo de vida de uma tarefa

```
submitTask(t)      → entra no heap do depto + todos os índices
assignAll()        → sai do heap para funcionário livre → retorna lista de ids
completeTask(id,t) → libera funcionário + remove dos índices "vivos" + pode gerar filha
                     Task* continua válida em owned_ e no KD-Tree histórico
```

### Flags de R21

```cpp
engine.setUseNaiveIndex(false);  // AVL responde rangeQuery (padrão)
engine.setUseSkipIndex(true);    // SkipList responde rangeQuery
engine.setUseNaiveIndex(true);   // LinearIndex responde rangeQuery (R21 ligado)
// Os 3 índices são SEMPRE mantidos em paralelo; só muda qual responde
```

### Acessores

```cpp
engine.taskIndex()     // HashTable* — id → Task*
engine.orderedIndex()  // AVLTree*
engine.skipListIndex() // SkipList*
engine.clusterIndex()  // KDTree*
engine.lineage()       // UnionFind*
engine.naiveIndex()    // NaiveComponents*
engine.ownedTasks()    // vector<Task*> — todas as tarefas (históricas)
engine.originalCount() // tarefas do dataset original
engine.spawnedCount()  // tarefas-filhas geradas
```

---

## 7. Os 5 Binários

Compilados por `bash build.sh` → saem em `build/`.

### 7.1 `core_demo.exe` — Smoke Test do Núcleo

```
./build/core_demo.exe
```

Verifica as 10 estruturas individualmente. Resultado: **45/45 checks**.

Testes incluídos:
- Heap: ordem de extração, heapify, push/pop
- HashTable: put/get/remove, colisões
- CuckooHash: put/get/remove, rehash
- AVLTree: inserção, range_query, remoção, concordância com linear
- **SkipList:** size, levels > 1, range_query concordante com AVL, remoção, ausência após remoção
- LinearIndex: varredura
- UnionFind: union, find, connected, count
- NaiveComponents: add_edge, connected (BFS)
- KDTree: insert, nearest, k_nearest
- BruteForceNN: insert, nearest, concordância com KD-Tree

### 7.2 `hotel_sim.exe` — Simulação por Eventos Discretos

```
./build/hotel_sim.exe [config/hotel_config.cfg]
```

Roda simulação completa de 30 dias virtuais (praticamente instantânea via eventos discretos). Ao final imprime **5 seções**:

**Seção 1 — Resumo da Simulação**
```
========== RESUMO DA SIMULACAO ==========
Tempo virtual final : X.X dias
Tarefas do dataset  : 18000
Tarefas-filhas      : YYYY (geradas pela cadeia de spawn)
Total processado    : ZZZZ conclusoes
Pico de fila pend.  : PPPP tarefas
Fila pendente final : 0 (esperado 0)
```

**Seção 2 — Operação Analítica 1: Estatísticas por Departamento**
```
--- Estatisticas por departamento (operacao analitica 1) ---
Departamento     validas  mediaExec     desvio   prioridades[1..5]
limpeza             XXXX     270.0s    121.0s   [DD DD DD DD DD]
...
```

**Seção 3 — Operação Analítica 2: Previsão de Tendência (Média Móvel)**
```
--- Previsao de chegadas/hora (operacao analitica 2: media movel) ---
Departamento    baldes(h)  prev. prox. hora
limpeza               720          2.50
...
```
- Janela de 6 baldes de 1 hora
- `TrendForecaster` em `src/analytics/trend_forecaster.hpp`

**Seção 4 — Operação Analítica 3: Detecção de Outliers (k-NN + z-score)**
```
--- Deteccao de outliers (operacao analitica 3: k-NN + z-score) ---
Estatisticas globais : media=270.9s  desvio=121.1s  |z|_max_teorico=1.74
Tarefas avaliadas    : 54000
Outliers (|z|>1.5)  : 7462 (13.82%)
Top-5 tarefas mais discrepantes:
  id       depto             exec(s)  viz.media  z-local z-global
  2703     servico_quarto         60       60.0     0.00    -1.74 [OUTLIER]
  34741    limpeza                60       60.0     0.00    -1.74 [OUTLIER]
  ...
```

**Abordagem dual z-score** (detalhe crítico):
- `z_local = (exec - media_vizinhos) / desvio_vizinhos` — compara com os k=8 vizinhos via KD-Tree
- `z_global = (exec - media_global) / desvio_global` — compara com toda a distribuição
- `score_final = max(|z_local|, |z_global|)`
- **Por que dual?** A KD-Tree usa coordenadas (exec_time, priority) onde o eixo exec tem range=420 e priority tem range=4. A distância euclidiana é dominada pelo exec, então todos os vizinhos de qualquer tarefa têm exec quase idêntico → z_local ≈ 0 para todos com dados uniformes. O z_global resolve capturando extremos da distribuição Uniform[60,480]: media≈270, desvio≈121, |z_max|=1.74.
- Limiar: `Z_LIM = 1.5`

**Seção 5 — Índice Ordenado: Range Query Histórica (AVL + Skip List)**
```
--- Indice ordenado: range query no historico (AVL + Skip List) ---
Tarefas indexadas: AVL=54000  SkipList=54000
Departamento     AVL(p4-5)  Skip(p4-5)  concordam?
limpeza              XXXX        XXXX         sim
...
Conclusao: AVL e Skip List concordam em todos os departamentos: SIM
```

Nota: durante a simulação os índices ficam com tarefas *vivas*. Para demonstrar o range query histórico, o hotel_sim reconstrói AVL + SkipList temporárias com todas as 54000 tarefas ao final.

**Seção 6 — Lineage de Tarefas (Union-Find vs NaiveComponents)**
```
--- Lineage de tarefas (Union-Find vs NaiveComponents) ---
Total de tarefas (orig + filhas) : 72000
Componentes (UF)                 : 18000
Componentes (BFS ingenua)        : 18000
UF e BFS concordam               : SIM
Cadeias com > 1 tarefa           : XXXX
Tarefas isoladas (sem filhos)    : YYYY
Maior cadeia                     : ZZ tarefas
```

### 7.3 `benchmark.exe` — Curvas de Escalabilidade

```
./build/benchmark.exe
```

Mede todos os 5 pares para N crescente, gera CSV em `data/benchmark_results.csv` e chama gnuplot para gerar PNGs em `charts/`.

**Pares e o que é medido** (`src/benchmark/benchmark_runner.cpp`):

#### Par `lookup` — hash_table vs cuckoo_hash
- Operação: `hash_table_get` / `cuckoo_get` por id aleatório
- Métricas extras: taxa de colisão (HashTable) e número de rehashes (CuckooHash)
- Memória estimada: HashTable ~35 B/item, CuckooHash ~40 B/item

#### Par `range` — avl_tree vs skip_list vs linear_index
- Operação: range query `dept aleatório, prioridade 3..5`
- 3 estruturas medidas simultaneamente
- Complexidade: AVL O(log n + k), SkipList O(log n + k) esperado, Linear O(n)
- Memória estimada: AVL ~56 B/nó, SkipList ~52 B/nó, Linear ~24 B/slot

#### Par `connectivity` — union_find vs naive_components
- Operação: `uf_connected(a,b)` / `nc_connected(a,b)`
- n/2 arestas aleatórias, mesmas para os dois
- Memória: UnionFind ~8 B/item (parent + rank arrays), NaiveComponents ~32 B/item

#### Par `nearest` — kdtree vs bruteforce_nn
- Operação: `kdtree_nearest(x,y)` / `bfnn_nearest(x,y)`
- Pontos de consulta aleatórios em [0,600] x [1,5]
- Memória: KDTree ~56 B/nó, BruteForce ~24 B/entrada

#### Par `findmax` — heap vs varredura linear
- Operação: drenar todos os n elementos em ordem (n extrações)
- Heap: O(n log n) total. Linear: O(n²) (busca e remove o máximo n vezes)
- `heap_naive_find_max_index()` é a função baseline no núcleo

**CSV gerado:** `pair,structure,role,n,ops,insert_ms,remove_ms,query_ms,query_us_per_op,memory_kb,collision_rate`

**PNGs gerados** (via gnuplot com `popen("gnuplot","w")`):
```
charts/
  bench_findmax_tempo.png       bench_findmax_micros.png
  bench_lookup_tempo.png        bench_lookup_micros.png
  bench_range_tempo.png         bench_range_micros.png
  bench_connectivity_tempo.png  bench_connectivity_micros.png
  bench_nearest_tempo.png       bench_nearest_micros.png
  bench_memoria.png             bench_colisoes.png
```

**Curvas de referência teórica** são sobrepostas nos gráficos (O(n log n), O(n²), etc.).

### 7.4 `restriction_tests.exe` — 5 Testes de Restrição

```
./build/restriction_tests.exe [config/hotel_config.cfg]
```

Roda os 5 testes em sequência e gera gráficos em `charts/`.

#### R2 — Memória: Fila de Espera com Teto

- Dataset: 2000 tarefas, 1 departamento (DEPT_LIMPEZA), 2 funcionários
- Teto do heap: 200 tarefas por depto
- **Cenário A (sem teto):** todas entram direto, nenhuma espera
- **Cenário B (com teto):** excedentes vão para `waitQueue_`, entram quando heap abre espaço
- Métricas: pico de fila, admissões pela espera, espera_media (seg), espera_max
- **Conclusão:** limitar memória não perde tarefas, mas introduz atraso proporcional ao teto
- Gráfico: `charts/rest_r2_memoria.png`

#### R9 — Processamento: Amplificação de Carga em Horário de Pico

- Multiplicador: x4.0 (configurável via `r9_peak_multiplier`)
- Tarefas em `isPeakHour()` recebem cópias extras (multiplicador-1 cópias)
- Compara simulação baseline vs. simulação amplificada
- Métricas: total de tarefas, pico de fila nos dois cenários
- Gráfico: `charts/rest_r9_processamento.png`

#### R12 — Latência: Banco de Dados de Entrada Lento

- Simula leitura lenta do banco: `Restrictions::simulateDbLatency(p)` antes de cada `submitTask`
- Latência por leitura: 30ms (o cfg tem 500ms, mas o teste usa 30ms para rodar rápido)
- N=10 tarefas: sem latência vs. com latência (fator de degradação ≈ N×latência)
- Gráfico: `charts/rest_r12_latencia.png`

#### R18 — Dados: Corrupção + Tratamento

- Dataset: 10 000 tarefas, ~10% corrompidas (priority=0, exec_time=-1, corrupted=1)
- 3 estratégias comparadas:
  - `DISCARD` — detecta e descarta corrompidas (simplifica o dataset)
  - `QUARANTINE` — detecta e separa para revisão manual (sem alterar dados)
  - `CORRECT` — detecta e corrige (priority=3, exec_time=180s, limpa flag corrupted)
- Métricas: detectadas, descartadas/quarentenadas/corrigidas, falsos positivos, perdidas
- **Detecção por conteúdo** (não pela flag): priority==0 ou exec_time_sec<=0
- Gráfico: `charts/rest_r18_dados.png`

#### R21 — Algorítmica: AVL vs Skip List vs Índice Linear

- Dataset: 16 000 tarefas indexadas, 3 000 consultas range query (dept aleatório, prioridade 3..5)
- Mede os 3 índices sequencialmente:
  1. `engine.setUseNaiveIndex(false)` → AVL responde
  2. `engine.setUseSkipIndex(true)` → SkipList responde
  3. `engine.setUseNaiveIndex(true)` → LinearIndex responde
- **Resultados típicos observados:** AVL ~58ms, SkipList ~43ms, Linear ~257ms (~4.4x mais lento que AVL)
- Verifica concordância: `somaA == somaSL == somaB` (mesmo somatório de resultados)
- Gráfico: `charts/rest_r21_algoritmica.png` — barras com 3 valores + rótulos de razão

### 7.5 `dashboard.exe` — Painel em Tempo Real (FTXUI)

```
./build/dashboard.exe [config]            # UI interativa
./build/dashboard.exe --fast              # roda até o fim sem UI, imprime totais
./build/dashboard.exe --snapshot <dia>    # imprime estado do dia N e sai (texto puro)
```

- Usa FTXUI para gauge, vbox, hbox com cores
- Simulação em thread separada, comunica via `screen.PostEvent(ftx::Event::Custom)`
- Teclas: ESPAÇO=pausa, +/-=velocidade, q=sair
- `--snapshot N`: avança simulação até o dia N, imprime tabela por departamento (fila pendente, top prioridade, funcionários livres, ocupados)

**Bug corrigido:** `--snapshot` mostrava "Dia 0.00/00:00" porque a variável `vt` só era atualizada no loop interativo. Fix: `vt = std::min(snapshotDay * 86400.0, totalSeg);` antes de `processaAte(vt)`.

---

## 8. Arquitetura de Compilação

```bash
bash build.sh  # a partir da raiz do projeto
```

**Flags:**
- C: `-std=c11 -Wall -Wextra -O2`
- C++: `-std=c++17 -Wall -Wextra -O2 -I src`

**Linkagem:**
- `hotel_sim.exe`: `-static -static-libgcc -static-libstdc++` (totalmente estático)
- `benchmark.exe`, `restriction_tests.exe`, `dashboard.exe`: `-static-libgcc -static-libstdc++` (não totalmente estático — precisam de `popen()` e pthreads que dependem da CRT dinâmica do Windows)

**Dependências MSYS2:**
```
pacman -S mingw-w64-ucrt-x86_64-gcc
pacman -S mingw-w64-ucrt-x86_64-ftxui      # para dashboard.exe
pacman -S mingw-w64-ucrt-x86_64-gnuplot    # para gráficos em runtime
```

**Geração de gráficos:** `chart_generator.cpp` chama `popen("gnuplot", "w")` e escreve comandos gnuplot diretamente no pipe. Usa named data blocks `$D << EOD ... EOD`. Não precisa de arquivo intermediário.

---

## 9. Interação C11 ↔ C++17

- Todo arquivo `.h` do núcleo tem guarda `#ifdef __cplusplus extern "C" { #endif`
- O C++ inclui os headers diretamente (sem `extern "C"` extra no .cpp)
- `assignment_engine.hpp` agrupa todos os includes do núcleo em um único bloco `extern "C" { ... }`
- `main.cpp` e `restriction_tests.cpp` incluem headers do núcleo adicionais com bloco próprio:
  ```cpp
  extern "C" {
  #include "core/avl_tree.h"
  #include "core/skip_list.h"
  #include "core/union_find.h"
  #include "core/naive_components.h"
  }
  ```

---

## 10. Operação Analítica 3 — Detecção de Outliers (Detalhe Técnico)

Arquivo: `src/analytics/outlier_detector.{cpp,hpp}`

```cpp
namespace Outlier {
  struct Result {
      bool   isOutlier;
      int    neighborsUsed;
      double neighborMeanExec;   // média dos k vizinhos
      double neighborStdExec;    // desvio dos k vizinhos
      double zLocal;             // (exec_alvo - media_local) / desvio_local
      double zGlobal;            // (exec_alvo - media_global) / desvio_global
      double zscore;             // max(|zLocal|, |zGlobal|) com sinal de zGlobal
  };

  Result analyze(KDTree* kd, const Task* t, int k, double zThreshold,
                 double globalMean = -1.0, double globalStd = -1.0);
}
```

**Fluxo em `main.cpp`:**
1. Calcula `gMean` e `gStd` iterando `engine.ownedTasks()` — O(n)
2. Para cada tarefa não corrompida: `Outlier::analyze(kd, t, K=8, Z_LIM=1.5, gMean, gStd)`
3. Acumula em `vector<ZEntry>` com `{absZ, task*, result}`
4. Ordena por absZ decrescente, exibe top-5

**Problema do escalonamento da KD-Tree:**
- Coordenadas: (exec_time_sec, priority) → range exec = 420, range priority = 4
- Vizinhos sempre têm exec quase idêntico → z_local ≈ 0 para dados uniformes
- Solução: z_global usando stats da distribuição completa

---

## 11. Smoke Test — core_demo.c

Arquivo: `tests/core_demo.c`

- Escrito em C11 puro, sem C++
- **45/45 checks** (adicionados 7 checks de SkipList no último commit antes do atual)
- Funções de teste:
  - `teste_heap()` — max-heap, ordenação de extração
  - `teste_hash()` — hash table encadeamento
  - `teste_cuckoo()` — cuckoo hashing
  - `teste_avl_linear()` — AVL + LinearIndex, concordância entre os dois
  - `teste_skip_list()` — SkipList: size, levels, range_query concordante com AVL, remoção
  - `teste_union_find()` — Union-Find e NaiveComponents
  - `teste_kdtree()` — KD-Tree e BruteForceNN

**Checks da SkipList:**
1. `skiplist_size(sl) == N` após N inserções
2. `skiplist_levels(sl) > 1` (probabilístico, garantido para N=1000)
3. `nSL > 0 && nSL == nAVL` — range query retorna mesmo número que AVL
4. Todos os resultados respeitam filtro de depto e prioridade
5. Resultados em mesma ordem por id (concordância de ordenação)
6. `skiplist_remove(...)` retorna 1 e `skiplist_size == N - 1`
7. Tarefa removida ausente em nova range query

---

## 12. Estado Atual do Projeto

### Commits recentes
```
3ffd5b2  fix: corrige deteccao de outliers com z-score dual (local + global)
169e525  fix(dashboard): corrige --snapshot e remove --plain nao implementado
722202d  feat(hotel_sim): adiciona 3 secoes ausentes no output
6690451  test: adiciona verificacao da skip list ao core_demo (45/45 checks)
fc0b23e  docs: atualiza README, INSTALACAO e build.sh para refletir estado atual
53e383e  feat: adiciona Skip List como terceira estrutura para range queries
c9dba90  feat: geracao de graficos via gnuplot (benchmark + restricoes)
4aed955  feat: dashboard reescrito com FTXUI (341 -> 210 linhas)
d55f701  fix: spawn rules suportam multiplos destinos por departamento
```

### O que está completo
- [x] 10 estruturas implementadas em C11 (núcleo completo)
- [x] 5 pares comparáveis no benchmark (com SkipList como 3ª estrutura em `range`)
- [x] 5 testes de restrição (R2, R9, R12, R18, R21) com gráficos
- [x] 3 operações analíticas em `hotel_sim.exe` (stats por depto, média móvel, outliers)
- [x] Seção de range query histórica (AVL + SkipList concordam)
- [x] Seção de lineage (Union-Find vs NaiveComponents concordam)
- [x] Dashboard FTXUI funcional com `--fast` e `--snapshot`
- [x] `core_demo.exe` 45/45 checks
- [x] Geração de gráficos via gnuplot (benchmark + restrições)
- [x] README.md, INSTALACAO.md, build.sh atualizados

### Não há tarefas pendentes identificadas

---

## 13. Configuração

`config/hotel_config.cfg`:
```ini
employees.limpeza = 15
employees.manutencao = 8
employees.garagem = 5
employees.lavanderia = 6
employees.servico_quarto = 10
employees.cozinha = 12

spawn.servico_quarto = lavanderia:0.90,cozinha:0.40,limpeza:0.20,manutencao:0.05
spawn.lavanderia    = servico_quarto:0.80
spawn.cozinha       = servico_quarto:0.70,limpeza:0.10
spawn.manutencao    = limpeza:0.40,lavanderia:0.15
spawn.garagem       = manutencao:0.10
spawn.limpeza       = nenhum:1.00

dataset.total_tasks = 18000
dataset.simulated_days = 30
dataset.inject_corruption = false
dataset.corruption_rate = 0.10

restriction.r2_max_queue_size = 2000
restriction.r9_peak_multiplier = 4.0
restriction.r12_db_latency_ms = 500
restriction.r18_corruption_rate = 0.10
restriction.r21_use_naive_index = false
```
