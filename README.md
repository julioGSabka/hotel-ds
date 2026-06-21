# Sistema de Gestão de Tarefas Hoteleiras

Trabalho individual de **Estrutura de Dados (2026)**. Simula o fluxo contínuo de
tarefas de um hotel (limpeza, manutenção, garagem, lavanderia, serviço de quarto,
cozinha), designando-as a funcionários por prioridade, gerando tarefas-filhas em
cadeia e medindo o desempenho de **9 estruturas de dados** sob condições de restrição.

> O documento [`CONTEXTO_PROJETO.md`](CONTEXTO_PROJETO.md) traz todas as decisões de
> arquitetura e a justificativa de cada estrutura. **Leia-o antes de mexer no código.**

---

## Arquitetura em duas camadas

| Camada | Linguagem | Pasta | Responsabilidade |
|---|---|---|---|
| Núcleo | **C11 puro** | [`src/core/`](src/core/) | As 9 estruturas de dados + seus baselines ingênuos |
| Orquestração | **C++17** | [`src/engine/`](src/engine/), [`src/analytics/`](src/analytics/), [`src/benchmark/`](src/benchmark/) | Geração de dados, simulação, análises, benchmark |

A ligação C/C++ é feita por `extern "C"` nos headers do núcleo — arquivos `.cpp`
incluem os `.h` de `src/core/` diretamente, sem wrapper. **A lógica das estruturas
nunca é duplicada em C++.**

### As 9 estruturas e seus pares de comparação

Cada estrutura "avançada" tem um baseline "ingênuo" que resolve **o mesmo problema**
de forma reconhecidamente pior — é o que torna o benchmark metodologicamente válido.

| Finalidade | Avançada | Baseline ingênuo |
|---|---|---|
| Fila de prioridade (pendentes por depto) | Heap binário | varredura linear |
| Busca por id | Hash Table (chaining) | — |
| Busca por id (otimizada) | **Cuckoo Hashing** | Hash Table |
| Índice ordenado + range query | AVL Tree | Índice linear (= restrição R21) |
| Lineage (cadeias de tarefas) | Union-Find | BFS do zero |
| Agrupamento 2D / vizinho próximo | KD-Tree | força bruta |

---

## Como compilar

Requisitos: um compilador C/C++ com suporte a C11 e C++17 (testado com **GCC/MinGW
15.2**, MSYS2).

### Opção A — CMake (recomendada)

```bash
cmake -S . -B build
cmake --build build
```

Gera em `build/`: `core_demo`, `hotel_sim`, `benchmark`, `restriction_tests`.

> No Windows com MinGW, o `CMakeLists.txt` já força link estático da runtime C++
> (`-static-libstdc++`) para evitar conflito de `libstdc++-6.dll`. Se preferir o
> gerador de Makefiles do MinGW: `cmake -S . -B build -G "MinGW Makefiles"`.

### Opção B — script direto (sem CMake)

```bash
bash build.sh
```

Faz exatamente os mesmos binários em `build/`, útil quando o CMake não está instalado.

---

## Como rodar

Rode **a partir da raiz do projeto** (os binários procuram `config/hotel_config.cfg`):

```bash
./build/core_demo            # smoke test do núcleo C  -> 38/38 checks
./build/hotel_sim            # simulação de 30 dias + as 3 operações analíticas
./build/benchmark            # curvas de escalabilidade -> data/benchmark_results.csv
./build/restriction_tests    # os 5 testes de restrição (1 por categoria)
./build/dashboard            # painel de monitoramento em tempo real (ANSI)
```

Todos aceitam um caminho de config alternativo como 1º argumento, ex.:
`./build/hotel_sim outra_config.cfg`.

### Interface (dashboard)

Painel de **console em tempo real** (cores ANSI, sem dependências gráficas) que mostra
o fluxo de tarefas ao vivo: fila de pendentes por departamento, prioridade do topo do
heap, funcionários livres/ocupados e contadores globais.

```bash
./build/dashboard                              # interativo: ESPACO=pausa  +/-=velocidade  q=sair
./build/dashboard config/hotel_stress.cfg      # poucos funcionários -> filas crescem (ótimo p/ demo)
./build/dashboard --snapshot 15 --plain        # imprime 1 quadro do dia 15 (bom p/ print no relatório)
./build/dashboard --fast                        # roda até o fim sem pausar
```

---

## O que cada executável demonstra

- **`core_demo`** — 38 verificações diretas sobre as 12 estruturas e a consistência
  entre cada avançada e seu baseline.
- **`hotel_sim`** — simulação por **eventos discretos**: gera ~18.000 tarefas
  (Poisson/Gamma/categórica), faz o replay cronológico, designa funcionários, gera
  tarefas-filhas e imprime as **3 operações analíticas**: estatística por depto,
  previsão de chegadas (média móvel) e detecção de outliers (k-NN).
- **`benchmark`** — mede tempo de construção e de consulta dos pares comparáveis em
  `n = 1k…16k` e grava o CSV das curvas de escalabilidade.
- **`restriction_tests`** — 1 teste por categoria de restrição:
  R2 (memória/teto de fila), R9 (processamento/pico), R12 (latência),
  R18 (dados/corrupção + tratamento), R21 (algorítmica/AVL→linear).
- **`dashboard`** — interface de monitoramento em tempo real no console (ver acima).

---

## Configuração

Tudo é ajustável em [`config/hotel_config.cfg`](config/hotel_config.cfg) (formato
simples `chave = valor`, sem recompilar): nº de funcionários por departamento,
probabilidades da cadeia de tarefas-filhas, tamanho do dataset e parâmetros das 5
restrições.

---

## Estrutura de pastas

```
config/    hotel_config.cfg          configuração editável
data/       benchmark_results.csv    saída do benchmark
src/core/   .c/.h                     núcleo C11 (9 estruturas + baselines)
src/engine/                          orquestração C++ (config, dataset, engine, restrições)
src/analytics/                       estatística, previsão, detecção de outlier
src/benchmark/                       harness de benchmark + os 5 testes de restrição
src/gui/    console_dashboard.cpp    painel de monitoramento em tempo real (ANSI)
tests/      core_demo.c              smoke test do núcleo
CMakeLists.txt / build.sh           dois caminhos de build
```

---

## Uso de IA generativa

Conforme o enunciado, o apoio de IA limitou-se à **codificação**; o relatório técnico
é escrito sem IA. Os prompts e o link da conversa devem ser registrados no repositório
(ver `CONTEXTO_PROJETO.md`, Seção 14).
