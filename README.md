# Sistema de Gestão de Tarefas Hoteleiras

Trabalho da disciplina de Estrutura de Dados. Simula o fluxo contínuo de tarefas de um hotel (limpeza, manutenção, garagem, lavanderia, serviço de quarto, cozinha), designando-as a funcionários por prioridade, gerando tarefas-filhas em cadeia e medindo o desempenho de **10 estruturas de dados** sob condições de restrição.

> O documento [`CONTEXTO_PROJETO.md`](CONTEXTO_PROJETO.md) traz todas as decisões de arquitetura e a justificativa de cada estrutura. **Leia-o antes de mexer no código.**

---

## Arquitetura em duas camadas

| Camada | Linguagem | Pasta | Responsabilidade |
|---|---|---|---|
| Núcleo | **C11 puro** | [`src/core/`](src/core/) | As 10 estruturas de dados + baselines ingênuos |
| Orquestração | **C++17** | [`src/engine/`](src/engine/), [`src/analytics/`](src/analytics/), [`src/benchmark/`](src/benchmark/) | Geração de dados, simulação, análises, benchmark, gráficos |

A ligação C/C++ é feita por `extern "C"` nos headers do núcleo - arquivos `.cpp` incluem os `.h` de `src/core/` diretamente, sem wrapper. A lógica das estruturas nunca é duplicada em C++.

---

## As 10 estruturas e seus 4 pares de benchmark

O benchmark compara estruturas que resolvem o mesmo problema. O Heap binário está presente no núcleo (e no `core_demo`), mas não integra nenhum par de benchmark pois não há baseline de complexidade comparável de forma justa.

| Par | Estruturas Comparadas | Finalidade |
|---|---|---|
| `lookup` | Cuckoo Hashing e Hash Table | Busca de tarefa por ID
| `range` | AVL Tree, Skip List e LinearIndex | Consulta por Intervalos de Prioridade|
| `connectivity` | UnionFind e NaiveComponents | Monitoramento de relações entre tarefas pai e filha |
| `nearest` | KD-Tree e BruteForceNN | Busca de tarefas mais semelhantes por prioridade e tempo de execução |

**Estruturas da ementa:** Heap, AVL Tree, Hash Table.  
**Fora da ementa:** Cuckoo Hashing, Skip List, Union-Find, KD-Tree.

---

## Como compilar

**Requisitos:** GCC/MinGW com C11 + C++17 (testado com MSYS2 UCRT64, GCC 15.2), FTXUI instalada (para o dashboard), gnuplot no PATH (para geração de gráficos).

Veja [`INSTALACAO.md`](INSTALACAO.md) para o passo a passo completo.

```bash
bash build.sh
```

Gera em `build/`: `core_demo.exe`, `hotel_sim.exe`, `benchmark.exe`, `restriction_tests.exe`, `dashboard.exe`.

---

## Como rodar

Rode **a partir da raiz do projeto** (os binários procuram `config/hotel_config.cfg`):

```bash
./build/core_demo.exe            # Teste de funcionamento das 10 estruturas
./build/hotel_sim.exe            # Simulação de 30 dias + as 3 operações analíticas adicionais
./build/benchmark.exe            # Analise de desempenho entre pares de estruturas
./build/restriction_tests.exe    # Realização de Testes de Restrição
./build/dashboard.exe            # Painel de Visualização de Simulação
```

Todos aceitam um caminho de config alternativo como 1º argumento, que represneta um ambiente de estresse no hotel (redução do número de funcionários):
```bash
./build/hotel_sim.exe config/hotel_stress.cfg
```

### Dashboard

Painel de console em tempo real (FTXUI) com fila de pendentes por departamento, prioridade do topo do heap, funcionários livres/ocupados e contadores globais. Serve como uma visuliação inetrativa do fluxo de dados de um mês de ooperação. 

```bash
./build/dashboard.exe                             # Simulação de fluxo normal
./build/dashboard.exe config/hotel_stress.cfg     # Simulação em condição de estresse, com a redução do número de funcionários
./build/dashboard.exe --snapshot 15               # Imprime o quadro do dia 15
./build/dashboard.exe --fast                      # Roda até o fim sem interação
```

> Requer terminal com suporte ANSI (Windows Terminal, terminal do VS Code). Não funciona no `cmd.exe` padrão.

### Gráficos gerados

`benchmark.exe` e `restriction_tests.exe` chamam **gnuplot** no final de suas execuções e geram gráficos de desempenho em `charts/`:

| Arquivo | Conteúdo |
|---|---|
| `bench_<par>_tempo.png` | Avalia o tempo de execução das função de inserão, busca e remoção de todas as estruturas do par |
| `bench_<par>_us_op.png` | Exibe o tempo de bsuca por operação em relação curva teórica de referência esperada |
| `bench_memoria.png` | Avalia o uso de memória estimado de todas as estruturas no maior maior volume de tarefas simulado |
| `bench_colisoes.png` | Avalia o número de colisões dentro das estruturas de HashTable e CuckooTable |
| `rest_r2.png` … `rest_r21.png` | Gráficos de cada teste de restrição |

Instale gnuplot se ainda não tiver: `pacman -S mingw-w64-ucrt-x86_64-gnuplot`.

---

## O que cada executável demonstra

- **`core_demo`** - Verificações diretas sobre o funcionamento das estruturas de dados implementadas e da operação entre os pares equivalentes.

- **`hotel_sim`** - Principal executavel do projeto. Trata-se de uma simulação de eventos discretos que recria a operação de 30 dias de um hotel. O módulo gera 18.000 tarefas e gerencia o fluxo contínuo de atendimento, alocação de funcionários e a reação em cadeia de tarefas-filhas. Ao final, o simulador executa 3 operações analíticas:
  1. Estatística por departamento (média, desvio, moda de prioridade)
  2. Previsão de chegadas (média móvel de 7 dias)
  3. Detecção de outliers
Por fim ainda avalia a operação de busca no historico (por meio da Arvore AVL e SkipList) e a analise de cadeias de atrefas-filhas (Por meio de UnionFind e NaiveComponents)

- **`benchmark`** - Realiza testes de benchmark de cada par de estruturas de dados de acordo com suas funções no sistema, em diferentes volumes de tarefas. Avalia as funções de inserção, busca e remoção de cada uma, além do peso computacional, gerando graficos para analise um arquivo de dados em `data/benchmark_results.csv`. Usa como métricas: tempo (ms), µs/op, memória estimada (KB), taxa de colisões, complexidade assintótica real vs teórica.

- **`restriction_tests`** - Aplica testes de restrição obedecendo as categorias solicitadas no projeto:
  - **R2 Memória** - Implementa um teto da fila de pendentes de cada departamento; mede o tempo de espera em uma fila de overflow.
  - **R9 Processamento** - Aplica um multiplicador de carga no horário de pico; mede o pico de fila e o tempo para tratar com esse aumento.
  - **R12 Latência** - Insere um atraso artificial de persistência aplicado após cada conclusão de tarefa (simula gravação em BD lento) e avalia o impacto desse atraso no sistema.
  - **R18 Dados** - Roda uma simulação corrompendo ~10% das tarefas geradas e aplica 3 estratégias de tratamento (DISCARD, QUARANTINE, CORRECT)
  - **R21 Algorítmica** - Compara AVL Tree, Skip List e LinearIndex para a mesma carga de operações e solicitações de consulta e verifica o impacto de uma estrutura ineficiente no sistema.


- **`dashboard`** - Interface de monitoramento em tempo real de uma simulação de fluxo de tarefas (ver acima).

---

## Configuração

O comportamento de toda a simulação, do benchmark e dos testes de restrição pode ser customizado sem a necessidade de recompilar o código-fonte. Quando qualquer parâmetro é alterado nos arquivos `.cfg`, as mudanças são aplicadas imediatamente na próxima execução dos binários.

O arquivo [`config/hotel_config.cfg`](config/hotel_config.cfg) contém as configurações padrão do hotel, em relação ao número de funcionários por departamento, parâmetros de análise, benchmarks, geração de tarefas-filhas, restrições etc.

O arquivo [`config/hotel_stress.cfg`](config/hotel_stress.cfg) representa um cenário de estresse configurado com uma quantidade drasticamente reduzida de funcionários - ideal para observar o acúmulo de tarefas e o crescimento das filas no Dashboard.

---

## Estrutura de pastas

```
.
├── config/                  # Arquivos de configuração editáveis (.cfg)
│   ├── hotel_config.cfg     # Parâmetros operacionais padrão do hotel
│   └── hotel_stress.cfg     # Cenário de estresse (redução de funcionários)
├── data/                    # Dados brutos gerados
│   └── benchmark_results.csv# Saída dos testes de desempenho em formato CSV
├── charts/                  # Gráficos de performance gerados pelo gnuplot (*.png)
├── docs/                    # Documentação técnica complementar e Relatório
├── src/                     # Código-fonte do projeto
│   ├── core/                # Núcleo em C11 puro (estruturas de dados e e)
│   ├── engine/              # Orquestração em C++17 (gerador de dados, relógio virtual e motor de atribuição)
│   ├── analytics/           # Módulos de estatística e detecção de outliers
│   ├── benchmark/           # Comparação de estruturas e testes de restrição
│   └── gui/                 # Painel interativo em tempo real via terminal (FTXUI)
├── tests/                   # Testes de validação
│   └── core_demo.c          # Teste de funcionamento das estruturas
└── build.sh                 # Script automatizado de compilação do projeto
```

---

## Uso de IA generativa

Conforme o enunciado, o apoio de IA limitou-se à **codificação**; o relatório técnico é escrito sem IA. Os prompts e o link das conversas estão registrados em `CONTEXTO_PROJETO.md`, Seção 14.