# Sistema de Gestão Hoteleira — Contexto do Projeto
### Disciplina: Estrutura de Dados 2026 | Documento de continuidade para Claude Code

---

## 1. Sobre este documento

Este arquivo resume **tudo** o que foi decidido e construído numa sessão de planejamento
e implementação inicial feita em chat com o Claude (claude.ai), para que o desenvolvimento
possa continuar no **Claude Code** sem precisar re-discutir decisões já tomadas.

**Regra de uso:** leia este documento inteiro antes de escrever qualquer código novo. As
decisões na Seção 4 estão fechadas — não as reabra sem que o usuário peça explicitamente.
A Seção 11 é a lista de próximos passos, em ordem de prioridade.

---

## 2. Contexto acadêmico (resumo do enunciado original)

Trabalho **individual** de Estrutura de Dados. Requisitos principais extraídos do PDF do
enunciado (`estrutura_de_dados_2026.pdf`):

- Sistema deve gerenciar um **fluxo contínuo de dados em tempo real** (inserção, consulta,
  atualização, remoção).
- Mínimo de **5 estruturas de dados**: 3 "de ementa" (cobertas no curso) + 2 "fora da
  ementa" (escolhidas de uma lista de 8: Skip List, Trie, Bloom Filter, KD-Tree, Cuckoo
  Hashing, Fenwick Tree, Disjoint Set, Segment Tree).
- **Pelo menos 1 estrutura otimizada**, comparada com sua versão original.
- **3 operações adicionais** além de inserir/remover/buscar (ex.: estatística, simulação/
  previsão, classificação/agrupamento).
- Dataset sintético ou real, **mínimo 10.000 amostras** (justificar se for sintético).
- **5 testes em condições de restrição**, exatamente 1 de cada uma das 5 categorias
  (Memória, Processamento, Latência, Dados, Algorítmica/Estrutural).
- **Benchmark apenas entre estruturas comparáveis** (mesma finalidade) — comparar
  estruturas com propósitos diferentes (ex. AVL vs Bloom Filter) é **metodologicamente
  inválido** e anula a pontuação do item, mesmo que a medição exista. Isso foi o critério
  mais importante usado para desenhar a arquitetura (ver Seção 6).
- Métricas exigidas: tempo de inserção/remoção/busca, uso de memória, taxa de colisão
  (hash), tempo médio de consulta, escalabilidade, latência média, complexidade
  assintótica real vs teórica.
- Entrega: repositório GitHub com código documentado, executável, relatório técnico, e
  **documentação do uso de IA generativa** — trechos gerados por IA devem ser
  identificados, com link de todas as conversas e todos os prompts usados.
- **O relatório NÃO pode ser escrito por IA.** Apoio de IA só é permitido na codificação.
- Avaliação: 10 itens de 1 ponto + arguição oral de 15 min — o aluno precisa **saber
  explicar e localizar no código** qualquer parte do trabalho, mesmo que funcione
  corretamente; não saber explicar gera perda de nota nesse item específico.

---

## 3. A ideia do projeto

**Sistema de Gestão de Tarefas Hoteleiras.** Cada tarefa representa um serviço do hotel:

- Departamento responsável: Limpeza, Manutenção, Garagem, Lavanderia, Serviço de
  Quarto, Cozinha.
- Funcionário designado (cada departamento tem N funcionários).
- Prioridade (1 a 5) e tempo de execução estimado.
- Tarefas chegam continuamente (geradas sinteticamente), são designadas a um
  funcionário livre do departamento certo, organizadas por prioridade, e ao serem
  concluídas saem do sistema e **podem gerar tarefas-filhas** em outro departamento
  (ex.: Serviço de Quarto limpa o quarto → gera tarefa de Lavanderia).

---

## 4. Decisões de arquitetura fechadas

| Decisão | Escolha | Status |
|---|---|---|
| Linguagem do núcleo (estruturas de dados) | **C puro (C11)** — structs + funções | ✅ Implementado |
| Linguagem da camada de orquestração | **C++ (C++17)** — pode usar classes/STL | ✅ Implementado, ⚠️ não compilado ainda |
| Interface | **GUI gráfica**: Dear ImGui + SDL2 + ImPlot (recomendação aceita pelo usuário) | ⬜ Não iniciado |
| Processamento temporal | **Híbrido**: dataset sintético pré-gerado, replay em streaming com velocidade ajustável (`SimulationClock`) | ✅ Implementado (`simulation_clock.hpp`) |
| Funcionários por depto / regras de tarefas-filhas | Configurável em arquivo `.cfg`, com defaults editáveis | ✅ Implementado (`config_loader`, `hotel_config.cfg`) |
| Tamanho do dataset | **~18.000 amostras / 30 dias simulados** | ✅ Implementado (`data_generator`) |

A linguagem mista (C no núcleo / C++ na orquestração) funciona via `extern "C"` nos
headers do núcleo — **já está assim em todos os headers de `src/core/`**, então arquivos
`.cpp` podem incluir esses headers `.h` diretamente sem nenhum wrapper extra.

---

## 5. Mapeamento de estruturas de dados (status atual)

| Papel no sistema | Estrutura | Categoria | Arquivo | Status |
|---|---|---|---|---|
| Fila de prioridade das tarefas pendentes (uma por departamento) | **Heap binário** | Ementa | `src/core/heap.{h,c}` | ✅ Implementado e testado |
| Índice O(1) de tarefas por ID | **Hash Table** (chaining) | Ementa | `src/core/hash_table.{h,c}` | ✅ Implementado e testado |
| Índice ordenado por (depto, prioridade, horário) p/ range query | **AVL Tree** | Ementa | `src/core/avl_tree.{h,c}` | ✅ Implementado e testado |
| Agrupamento de tarefas similares (tempo×prioridade) | **KD-Tree** | Fora da ementa | `src/core/kdtree.{h,c}` | ✅ Implementado e testado |
| Rastreio de cadeias de tarefas geradas (lineage) | **Union-Find** | Fora da ementa | `src/core/union_find.{h,c}` | ✅ Implementado e testado |
| Otimização do lookup por ID | **Cuckoo Hashing** (vs. Hash Table) | Estrutura otimizada | `src/core/cuckoo_hash.{h,c}` | ✅ Implementado e testado |
| Baseline ingênuo p/ comparar com AVL (Restrição R21) | Índice linear não-balanceado | Baseline de comparação | `src/core/linear_index.{h,c}` | ✅ Implementado e testado |
| Baseline ingênuo p/ comparar com Union-Find | Busca de componentes via BFS "do zero" | Baseline de comparação | `src/core/naive_components.{h,c}` | ✅ Implementado e testado |
| Baseline ingênuo p/ comparar com KD-Tree | Busca por força bruta (vizinho mais próximo) | Baseline de comparação | `src/core/bruteforce_nn.{h,c}` | ✅ Implementado e testado |

**Todas as 9 estruturas acima já foram compiladas com `gcc -std=c11 -Wall -Wextra -O2`
(zero warnings) e validadas por um smoke test (`tests/core_demo.c`, 28/28 checks
passaram).** Ver Seção 10 para o comando exato.

---

## 6. Por que cada comparação é válida (filosofia central do benchmark)

O enunciado pune comparações entre estruturas de finalidades diferentes. Por isso, **cada
estrutura "avançada" tem um par "ingênuo" que resolve EXATAMENTE o mesmo problema**:

| Estrutura otimizada | Baseline ingênuo | Problema comum |
|---|---|---|
| Hash Table | Cuckoo Hashing | Lookup por chave inteira |
| AVL Tree | Índice linear (`linear_index`) | Busca/indexação ordenada — também usado como **Restrição R21** |
| Union-Find | `naive_components` (BFS do zero) | Conectividade entre dois nós |
| KD-Tree | `bruteforce_nn` | Vizinho mais próximo em 2D |
| Heap | Varredura linear (`heap_naive_find_max_index`, já implementada em `heap.c`) | Encontrar o elemento de maior prioridade |

Use essa tabela diretamente no relatório como justificativa metodológica — é exatamente
o que o professor pede.

---

## 7. Restrições escolhidas (1 por categoria, conforme exigido)

| Categoria | Restrição | Onde é aplicada |
|---|---|---|
| Memória | **R2** — limite máximo da fila de pendentes (config: `restriction.r2_max_queue_size`, default 2000) | `restriction_scenarios.hpp` (`exceedsMemoryLimit`) — **falta** chamar isso no loop principal/`AssignmentEngine` |
| Processamento | **R9** — multiplicador de carga em horário de pico (config: `restriction.r9_peak_multiplier`) | `restriction_scenarios.hpp` (`applyPeakLoad`) — **falta** integrar ao `DataGenerator` |
| Latência | **R12** — delay artificial simulando banco de dados lento (config: `restriction.r12_db_latency_ms`) | `restriction_scenarios.hpp` (`simulateDbLatency`) — **falta** chamar no caminho de persistência (ainda não existe módulo de persistência/log) |
| Dados | **R18** — corrupção de ~10% das tarefas (config: `restriction.r18_corruption_rate`) | ✅ Já implementado em `data_generator.cpp` (flag `corrupted` na `Task`) — falta o **módulo de tratamento de dados** que trata/filtra essas tarefas (rubric item 4) |
| Algorítmica/Estrutural | **R21** — substituir AVL por índice linear ingênuo (config: `restriction.r21_use_naive_index`) | `restriction_scenarios.hpp` (`useNaiveIndex`) — a estrutura `linear_index` já existe e já é mantida em paralelo com a AVL dentro do `AssignmentEngine`; falta só usar essa flag para decidir qual reportar como "produção" num cenário de teste |

---

## 8. As 3 operações analíticas adicionais

| # | Operação | Arquivo | Status |
|---|---|---|---|
| 1 | Estatística (média/desvio padrão de exec. time, distribuição de prioridade por depto, ignora tarefas corrompidas) | `src/analytics/statistics.{hpp,cpp}` | ✅ Implementado, ⚠️ não compilado |
| 2 | Previsão de tendência (média móvel de chegadas por depto, janela configurável) | `src/analytics/trend_forecaster.hpp` | ✅ Implementado, ⚠️ não compilado |
| 3 | Classificação/agrupamento (K-vizinhos-mais-próximos via KD-Tree, para detectar tarefas atípicas/outliers) | `src/core/kdtree.c` (`kdtree_k_nearest`) | ✅ Núcleo implementado e testado; **falta** a camada de "detecção de outlier" propriamente dita (ex.: comparar tarefa nova com média dos k vizinhos e flagar se exec_time desviar muito) |

---

## 9. Estrutura de arquivos atual do projeto

```
hotel_ds_project/
├── config/
│   └── hotel_config.cfg          ✅ funcionários/depto + regras de spawn + params de dataset/restrição
├── data/                          ⬜ vazio (dataset gerado em runtime, não persistido ainda)
├── docs/                          ⬜ vazio (relatório técnico vai aqui — NÃO pode ser escrito por IA)
├── src/
│   ├── core/                      ✅ TODO compilado e testado (ver Seção 10)
│   │   ├── common.{h,c}           Department enum + nomes
│   │   ├── task.{h,c}             struct Task
│   │   ├── employee.{h,c}         struct Employee
│   │   ├── heap.{h,c}             fila de prioridade
│   │   ├── hash_table.{h,c}       hash table c/ chaining
│   │   ├── cuckoo_hash.{h,c}      cuckoo hashing (otimizada)
│   │   ├── avl_tree.{h,c}         AVL c/ chave composta + range query
│   │   ├── linear_index.{h,c}     baseline ingênuo (R21)
│   │   ├── union_find.{h,c}       disjoint set
│   │   ├── naive_components.{h,c} baseline ingênuo (BFS)
│   │   ├── kdtree.{h,c}           KD-Tree 2D
│   │   └── bruteforce_nn.{h,c}    baseline ingênuo (NN)
│   ├── engine/                    ⚠️ implementado, NUNCA compilado ainda
│   │   ├── config_loader.{hpp,cpp}     parser do .cfg
│   │   ├── simulation_clock.hpp        relógio virtual (header-only)
│   │   ├── spawn_rules.hpp             regras de tarefa-filha (header-only)
│   │   ├── data_generator.{hpp,cpp}    gerador sintético (Poisson/Gamma/categórica)
│   │   └── assignment_engine.{hpp,cpp} ORQUESTRADOR — liga todas as 9 estruturas
│   ├── analytics/                 ⚠️ implementado, NUNCA compilado ainda
│   │   ├── statistics.{hpp,cpp}
│   │   └── trend_forecaster.hpp        (header-only)
│   ├── benchmark/                 ⚠️ implementado, NUNCA compilado ainda
│   │   ├── benchmark_runner.{hpp,cpp}  timing harness p/ os 4 pares comparáveis + CSV
│   │   └── restriction_scenarios.hpp   parâmetros das 5 restrições (header-only)
│   ├── gui/                       ⬜ VAZIO — nada criado ainda
│   └── main.cpp                   ⬜ NÃO EXISTE AINDA — próximo passo crítico
├── tests/
│   ├── core_demo.c                ✅ smoke test do núcleo C (28/28 checks)
│   └── core_demo                  binário já compilado (pode apagar e recompilar)
└── CMakeLists.txt                 ⬜ NÃO EXISTE AINDA — próximo passo crítico
```

---

## 10. O que já foi validado (compilado e rodado com sucesso)

**Apenas o núcleo C (`src/core/`) foi compilado e testado até agora.** Comando usado
(rodar a partir da raiz do projeto):

```bash
gcc -std=c11 -Wall -Wextra -O2 \
  src/core/common.c src/core/task.c src/core/employee.c src/core/heap.c \
  src/core/hash_table.c src/core/cuckoo_hash.c src/core/avl_tree.c \
  src/core/linear_index.c src/core/union_find.c src/core/naive_components.c \
  src/core/kdtree.c src/core/bruteforce_nn.c \
  tests/core_demo.c -o tests/core_demo -lm

./tests/core_demo
# Resultado obtido: "=== Resultado: 28/28 checks passaram ==="
```

Compilou **sem nenhum warning** com `-Wall -Wextra`. Isso cobre: Heap (desempate
correto por `created_at`), Hash Table + Cuckoo (lookup, remoção, métricas de colisão/
rehash), AVL + índice linear (altura logarítmica, range query, remoção), Union-Find +
busca ingênua (consistência entre as duas implementações), KD-Tree + força bruta
(mesma distância mínima encontrada por ambas, k-NN).

**A camada C++ (`engine/`, `analytics/`, `benchmark/`) ainda NUNCA foi compilada.**
É esperado que a primeira tentativa de compilação revele erros (includes faltando,
problemas de linkagem C/C++, etc.) — isso é trabalho normal de continuidade, não um
sinal de que o design está errado.

---

## 11. Próximos passos (em ordem de prioridade)

1. **Escrever `CMakeLists.txt`** na raiz do projeto:
   - Biblioteca estática `hotel_core` (C11) a partir de `src/core/*.c`.
   - Biblioteca estática `hotel_engine` (C++17) a partir de `src/engine/*.cpp`,
     `src/analytics/*.cpp`, `src/benchmark/*.cpp`, linkando com `hotel_core`.
   - Executável `core_demo` a partir de `tests/core_demo.c` (já validado manualmente,
     só formalizar no CMake).
   - Target da GUI (`hotel_dashboard`) atrás de uma opção `BUILD_GUI` (default `OFF`
     por enquanto, já que SDL2/ImGui ainda não foram integrados) — usar `FetchContent`
     para Dear ImGui (`github.com/ocornut/imgui`, tag `v1.90.4` ou mais recente) e
     ImPlot (`github.com/epezent/implot`), e `find_package(SDL2)` para a SDL2 (precisa
     estar instalada no sistema via apt/vcpkg/etc.).
2. **Compilar a camada C++ pela primeira vez** e corrigir os erros que aparecerem.
   Pontos de atenção conhecidos:
   - `assignment_engine.hpp` inclui vários headers C com `extern "C" { ... }` — confirmar
     que todos os includes relativos (`../core/...`) resolvem corretamente a partir da
     estrutura de diretórios do CMake.
   - `benchmark_runner.cpp` usa `<sys/stat.h>` (POSIX) para checar se o CSV já existe —
     funciona em Linux/Mac; se for compilar no Windows, trocar por `std::filesystem::exists`.
3. **Criar `src/main.cpp`** — um loop de simulação por eventos discretos, **console-only**
   (sem GUI ainda), para validar o `AssignmentEngine` ponta a ponta:
   - Carregar `ConfigLoader` a partir de `config/hotel_config.cfg`.
   - Gerar dataset via `DataGenerator::generate(...)`.
   - Criar `AssignmentEngine` com capacidade = `total_tasks * 3` (margem para tarefas-filhas).
   - Loop: usar uma fila de eventos de conclusão (`std::priority_queue<{time, task_id}>`)
     intercalada com a lista de chegadas do dataset (já ordenada por `created_at`); a cada
     chegada, processar conclusões pendentes com `time <= chegada_atual`, chamar
     `submitTask`, depois `assignAll()`, e para cada id retornado por `assignAll()` agendar
     o evento de conclusão em `tempo_atual + task->exec_time_sec` (buscar a `Task*` via
     `hash_table_get(engine.taskIndex(), id)` antes de ela ser removida pela conclusão).
   - Ao final, imprimir estatísticas (`Statistics::computeByDepartment`) e rodar
     `BenchmarkRunner` para alguns tamanhos crescentes (ex.: 1k, 2k, 4k, 8k, 16k),
     escrevendo num CSV em `data/benchmark_results.csv`.
4. **Validar consistência end-to-end**: rodar o `main.cpp` e confirmar que filas não
   crescem indefinidamente, funcionários são liberados corretamente, e tarefas-filhas
   são geradas nas proporções esperadas pelas regras do `hotel_config.cfg`.
5. **Implementar o módulo de tratamento de dados** (rubric item 4, ainda não tem arquivo
   dedicado): ao consumir o dataset gerado, decidir o que fazer com tarefas `corrupted=1`
   (ex.: descartar, corrigir com valor padrão, ou processar separadamente e logar) —
   importante para poder discutir no relatório a estratégia de tratamento.
6. **Integrar as 5 restrições ao loop de simulação** — hoje os parâmetros existem em
   `restriction_scenarios.hpp`, mas nada no `main.cpp`/`AssignmentEngine` ainda os usa de
   fato (ex.: aplicar `exceedsMemoryLimit` para descartar tarefas de baixa prioridade
   quando a fila enche; chamar `simulateDbLatency` ao "persistir" uma tarefa concluída).
7. **Construir a GUI** (`src/gui/dashboard_app.{hpp,cpp}`) — Dear ImGui + SDL2 + ImPlot,
   ainda não iniciado. Painéis sugeridos: fila de pendentes por depto (lista + heap
   visualizado), status dos funcionários, gráficos de benchmark (ImPlot), controle de
   velocidade do `SimulationClock` (slider).
8. **Rodar os benchmarks reais** em múltiplos tamanhos de entrada e gerar as curvas de
   escalabilidade exigidas pelo enunciado (tempo vs. n, em escala log-log se fizer
   sentido).
9. **Escrever o relatório técnico** — relembrando: **não pode ser escrito por IA**, só o
   código pode ter suporte de IA generativa.
10. **Documentar o uso de IA**: o enunciado exige link de todas as conversas e todos os
    prompts usados para o código gerado com apoio de IA. Guarde o link desta conversa do
    Claude.ai e, no Claude Code, mantenha um changelog de prompts relevantes.

---

## 12. Convenções de desenvolvimento (seguir no Claude Code)

- **Núcleo (`src/core/`) em C puro (C11)**: `struct` + funções, sem classes, sem STL.
  Todo header tem guarda `#ifdef __cplusplus extern "C" { ... } #endif` para poder ser
  incluído direto por arquivos `.cpp`.
- **Camada de orquestração (`engine/`, `analytics/`, `benchmark/`, `gui/`) em C++
  (C++17)**: pode usar classes, STL (`std::vector`, `std::unordered_map`, `std::deque`,
  `<random>`, `<chrono>`), mas sempre chamando as funções do núcleo C para qualquer
  operação sobre as 9 estruturas de dados — **a lógica das estruturas em si nunca deve
  ser duplicada em C++**.
- **Comentários em português**, explicando o *porquê* da decisão de projeto, não só o
  *o quê* (o relatório e a arguição cobram exatamente esse tipo de justificativa).
- **Toda estrutura "avançada" tem um par "ingênuo" implementado lado a lado**, com
  interface equivalente, especificamente para permitir benchmark justo (ver Seção 6).
  Ao adicionar qualquer estrutura nova, perguntar: "qual é o baseline ingênuo que
  resolve o mesmo problema, de forma reconhecidamente pior?"
- **Posse de memória das `Task*`**: as estruturas do núcleo (`Heap`, `HashTable`,
  `CuckooHash`, `AVLTree`, `LinearIndex`, `UnionFind`, `KDTree`, `BruteForceNN`) **nunca**
  são donas da memória das `Task*` que armazenam/indexam — só guardam o ponteiro. A
  única dona é `AssignmentEngine::owned_tasks_` (em `assignment_engine.cpp`), que chama
  `task_destroy` no destrutor. Não chamar `task_destroy` em nenhum outro lugar.
- **IDs**: tarefas do dataset original recebem ids sequenciais a partir de 0 (gerados
  pelo `DataGenerator`). Tarefas-filhas (geradas em runtime pelo `SpawnRules`/
  `AssignmentEngine::createChildTask`) recebem ids a partir de `max_tasks_capacity`
  (parâmetro passado na criação do `AssignmentEngine`) — **nunca reaproveitar essa faixa
  para outra coisa**, para garantir que ids nunca colidam.
- **Compilar e testar incrementalmente**: depois de escrever qualquer bloco novo de
  funcionalidade (uma estrutura, um módulo), compilar e rodar um smoke test antes de
  seguir adiante. Foi assim que o núcleo C foi validado (Seção 10) — manter o mesmo
  padrão para a camada C++.
- **Configuração sem dependências externas**: o arquivo `.cfg` usa formato simples
  `chave = valor` (ver `config_loader.cpp`), sem nenhuma lib de JSON/YAML — propositalmente,
  para manter a camada de configuração auditável e alinhada com o resto do projeto.

---

## 13. Conteúdo atual de `config/hotel_config.cfg` (referência)

```ini
# --- Funcionarios por departamento ---
employees.limpeza = 15
employees.manutencao = 8
employees.garagem = 5
employees.lavanderia = 6
employees.servico_quarto = 10
employees.cozinha = 12

# --- Regras de tarefas-filhas (cadeia de geracao) ---
spawn.servico_quarto = lavanderia:0.90
spawn.lavanderia = servico_quarto:0.80
spawn.cozinha = servico_quarto:0.95
spawn.manutencao = limpeza:0.40
spawn.garagem = manutencao:0.10
spawn.limpeza = nenhum:1.00

# --- Geracao sintetica do dataset ---
dataset.total_tasks = 18000
dataset.simulated_days = 30
dataset.inject_corruption = false
dataset.corruption_rate = 0.10

# --- Restricoes ---
restriction.r2_max_queue_size = 2000
restriction.r9_peak_multiplier = 4.0
restriction.r12_db_latency_ms = 500
restriction.r18_corruption_rate = 0.10
restriction.r21_use_naive_index = false
```

Esses valores são **defaults editáveis**, não precisam de recompilação para mudar.

---

## 14. Lembretes de conformidade com o enunciado (não esquecer)

- **Documentar uso de IA generativa**: o enunciado exige, no repositório, link de todas
  as conversas que geraram código + todos os prompts usados na versão final. Guardar o
  link desta conversa do Claude.ai é obrigatório.
- **O relatório técnico não pode ser escrito por IA** — só o código pode ter apoio de IA.
- **Validar o dataset sintético com o professor** se houver qualquer dúvida sobre se ele
  atende aos critérios mínimos de viabilidade (o enunciado pede isso explicitamente).
- **Arguição oral de 15 min**: cada decisão de projeto registrada neste documento (por
  que C/C++, por que cada estrutura, por que cada comparação é válida, por que essas 5
  restrições) deve poder ser explicada de cabeça, com o código aberto, sem consultar este
  arquivo.
