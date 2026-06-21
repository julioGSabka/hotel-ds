# Guia de Estruturas de Dados e Restrições
### Sistema de Gestão de Tarefas Hoteleiras — Apoio para apresentação e relatório

---

## Visão geral do sistema

O projeto gerencia um fluxo contínuo de tarefas de um hotel (limpeza, manutenção, garagem,
lavanderia, serviço de quarto, cozinha). Cada tarefa tem departamento, prioridade (1–5) e
tempo de execução. Funcionários são designados às tarefas pendentes e, ao concluir uma tarefa,
podem gerar tarefas-filhas em outro departamento (ex.: serviço de quarto → lavanderia).

O sistema usa **9 estruturas de dados em C puro**, cada uma com uma contraparte "ingênua" que
resolve o mesmo problema de forma reconhecidamente pior — isso garante que os benchmarks sejam
metodologicamente válidos (o enunciado exige comparações entre estruturas de mesma finalidade).

---

## As estruturas de dados

### 1. Heap Binário (ementa)

**Arquivo:** `src/core/heap.h` / `heap.c`

**Como funciona:**
Um heap binário máximo é uma árvore binária completa armazenada como array implícito. A
propriedade fundamental é: cada nó é maior ou igual a seus filhos. Como é um array, o pai
do elemento na posição `i` está em `(i-1)/2`, e os filhos estão em `2i+1` e `2i+2`.

- **Inserção (push):** insere no final do array e sobe ("sift up") trocando com o pai enquanto
  for maior — O(log n).
- **Remoção do máximo (pop):** troca a raiz com o último elemento, remove o último e desce
  ("sift down") trocando com o maior filho enquanto necessário — O(log n).
- **Peek (topo sem remover):** apenas retorna arr[0] — O(1).

**Para que serve no sistema:**
Uma instância por departamento. Mantém as tarefas pendentes ordenadas por urgência. Quando um
funcionário fica livre, o sistema faz `heap_pop` e obtém a tarefa mais urgente.

**Personalização para o projeto:**
O critério de comparação foi adaptado para o contexto hoteleiro. Não basta ordenar por
prioridade: se duas tarefas têm a mesma prioridade, a que chegou primeiro deve ser atendida
primeiro (critério FIFO, justo). A função de comparação usa:
1. Maior `priority` vem primeiro.
2. Empate de prioridade → menor `created_at` vem primeiro (chegou antes, sai antes).

Sem essa regra de desempate, tarefas de mesma prioridade sairiam em ordem arbitrária, o que
viola a expectativa de atendimento justo.

**Contraparte ingênua:** `heap_naive_find_max_index`
Mesma função: encontrar a tarefa mais urgente. Implementação: percorre o array inteiro e
devolve o índice do máximo — O(n). Para remover, troca com o último e decrementa o tamanho.
No benchmark, esta versão é n extrações × O(n) cada = O(n²) total, contra O(n log n) do heap.

| Operação | Heap | Varredura linear |
|---|---|---|
| Inserir | O(log n) | O(1) |
| Remover máximo | O(log n) | O(n) |
| n remoções | O(n log n) | O(n²) |

---

### 2. Hash Table com Chaining (ementa)

**Arquivo:** `src/core/hash_table.h` / `hash_table.c`

**Como funciona:**
A tabela hash é um array de listas ligadas (buckets). Para inserir ou buscar uma chave:
1. Aplica a função de hash à chave para obter o índice do bucket.
2. Percorre a lista ligada daquele bucket.

A função usada é a **multiplicação de Knuth**: `h(k) = floor(n × (k × φ mod 1))`, onde
φ = (√5−1)/2. Essa função distribui bem as chaves inteiras, minimizando colisões.

- **Colisão:** duas chaves diferentes caem no mesmo bucket. A lista ligada resolve isso
  (chaining), mas degrada a busca de O(1) para O(k) onde k é o comprimento da cadeia.
- **Fator de carga:** nº de elementos / nº de buckets. Quando cresce demais, as cadeias
  ficam longas e a busca degrada.

**Para que serve no sistema:**
Índice primário de tarefas por ID. Qualquer parte do sistema que precise recuperar uma
`Task*` pelo seu `id` usa `hash_table_get(engine.taskIndex(), id)` — O(1) médio.

**Métrica exposta:** `hash_table_collisions()` — total de colisões acumuladas nas inserções.
Permite comparar a qualidade da distribuição de hash vs. Cuckoo Hashing.

**Contraparte otimizada:** Cuckoo Hashing (ver próxima seção).

---

### 3. Cuckoo Hashing (fora da ementa — estrutura otimizada)

**Arquivo:** `src/core/cuckoo_hash.h` / `cuckoo_hash.c`

**Como funciona:**
Cuckoo Hashing mantém **duas tabelas** com **duas funções de hash distintas**. Cada chave
ocupa exatamente uma das duas posições possíveis (uma em cada tabela). A busca verifica no
máximo 2 posições — O(1) garantido no pior caso.

A inserção usa o mecanismo de "expulsão" (cuckoo = cuco, o pássaro que expulsa ovos):
1. Tenta inserir na posição da tabela 1.
2. Se ocupada, expulsa quem está lá e tenta recolocá-lo na tabela 2.
3. Repete até encontrar posição livre ou detectar ciclo.
4. Se ciclo: **rehash** (reconstrói as duas tabelas com o dobro da capacidade).

**Bug que foi corrigido durante o desenvolvimento:**
A versão inicial da função `insere_cru()` perdia a chave "carregada" quando o loop de
expulsão atingia o limite de tentativas — a chave simplesmente desaparecia. A correção foi
adicionar parâmetros de saída `int* orf_id, Task** orf_t` que retornam a chave órfã para o
chamador, que então a reinserida após o rehash.

**Personalização para o projeto:**
Duas funções de hash distintas usando constantes multiplicativas diferentes
(φ₁ = 0x9e3779b9, φ₂ = 0x6b8b4567), garantindo distribuição independente entre as tabelas.
O rehash dobra a capacidade e reinserí todas as chaves — a métrica `cuckoo_rehashes()`
conta quantas vezes isso aconteceu (análogo às colisões da hash table).

**Por que é "otimizada":**
A Hash Table tem O(1) médio mas O(n) no pior caso (todas as chaves no mesmo bucket).
O Cuckoo tem O(1) **garantido** na busca (sempre 2 posições, não mais). O custo é uma
inserção mais complexa e eventual rehash.

| Operação | Hash Table (chaining) | Cuckoo Hashing |
|---|---|---|
| Busca — caso médio | O(1) | O(1) |
| Busca — pior caso | O(n) | **O(1) garantido** |
| Inserção — caso médio | O(1) | O(1) amortizado |
| Memória extra | listas ligadas | duas tabelas fixas |

---

### 4. AVL Tree (ementa)

**Arquivo:** `src/core/avl_tree.h` / `avl_tree.c`

**Como funciona:**
Árvore Binária de Busca (BST) com a invariante de **balanceamento AVL**: a diferença de
altura entre as subárvores esquerda e direita de qualquer nó é no máximo 1 (fator de
balanceamento ∈ {-1, 0, 1}). Isso garante que a altura seja sempre O(log n).

Quando uma inserção ou remoção viola a invariante, a árvore se corrige com **rotações**:
- Rotação simples (LL ou RR): um único giro.
- Rotação dupla (LR ou RL): dois giros compostos.

Operações de busca, inserção e remoção: todas O(log n) no **pior caso** — diferente de
uma BST não-balanceada que pode degenerar para O(n) com chaves ordenadas.

**Personalização para o projeto:**
A AVL usa uma **chave composta de 4 campos** em vez de uma chave simples:
`(departamento, prioridade, created_at, id)`.

Isso permite que uma única árvore indexe todas as tarefas e responda a consultas do tipo
"tarefas do departamento limpeza com prioridade entre 3 e 5" sem varredura total —
a `avl_range_query` percorre apenas o subconjunto relevante com poda (pruning) nas
subárvores fora do intervalo.

**Para que serve no sistema:**
Índice ordenado para range queries analíticas: estatísticas por departamento/prioridade,
comparações entre departamentos, relatórios filtrados.

**Contraparte ingênua:** LinearIndex (`src/core/linear_index.h`)
Array não-ordenado com range query por varredura — O(n) por consulta. É também a estrutura
usada no **Teste de Restrição R21** (ver seção de restrições).

| Operação | AVL Tree | LinearIndex |
|---|---|---|
| Inserir | O(log n) | O(1) |
| Buscar | O(log n) | O(n) |
| Range query | O(log n + k) | O(n) |
| Altura máxima | O(log n) | — |

Resultado real no benchmark (16.000 tarefas, 3.000 consultas): AVL ~0.02ms por consulta,
linear ~0.09ms — fator 4,3×, com resultados idênticos (validação de correção).

---

### 5. Índice Linear / LinearIndex (baseline ingênuo)

**Arquivo:** `src/core/linear_index.h` / `linear_index.c`

**Como funciona:**
Array dinâmico não-ordenado. Inserção: adiciona no final — O(1). Range query: percorre
todo o array comparando cada elemento com o filtro — O(n).

**Para que serve no sistema:**
Dois papéis: (a) contraparte ingênua da AVL no benchmark, (b) implementação que entra
em produção quando a **Restrição R21** (algorítmica) é ativada, forçando o sistema a usar
a versão degradada e permitindo comparar os tempos reais.

---

### 6. Union-Find / Disjoint Set (fora da ementa)

**Arquivo:** `src/core/union_find.h` / `union_find.c`

**Como funciona:**
Mantém uma **floresta de árvores**, onde cada árvore representa um conjunto disjunto. Cada
elemento aponta para seu pai; a raiz da árvore é o representante do conjunto.

Duas operações fundamentais:
- **Find(x):** sobe até a raiz de x para encontrar o representante.
- **Union(a, b):** une os conjuntos de a e b juntando as duas raízes.

**Otimizações implementadas:**
1. **Compressão de caminho (path compression):** durante o `find`, faz todos os nós no
   caminho apontarem direto para a raiz. Consultas futuras ficam O(1).
2. **União por rank:** sempre une a árvore menor sob a maior. Evita árvores degeneradas
   (listas ligadas) que tornariam o find O(n).

Com as duas juntas, o custo amortizado é O(α(n)) — praticamente constante para qualquer
n real (α é a função inversa de Ackermann, que vale ≤ 4 para n ≤ 10⁸⁰).

**Para que serve no sistema:**
Rastrear **linhagem de tarefas** (lineage). Quando uma tarefa A gera uma tarefa-filha B,
fazemos `uf_union(A.id, B.id)`. Depois podemos responder em ~O(1): "A e B pertencem à
mesma cadeia de geração?" (`uf_connected`) ou "quantas cadeias independentes existem?"
(`uf_count`). No final da simulação: 18.000 tarefas originais + 36.000 filhas = 54.000
nós, com as cadeias rastreadas sem custo de memória extra por consulta.

**Contraparte ingênua:** NaiveComponents (`src/core/naive_components.h`)
Armazena a lista de arestas (pares pai-filho). Para cada consulta de conectividade, faz
uma **BFS completa do zero** sobre todas as arestas — O(V + E) por consulta. Com 54.000
nós e consultas frequentes, isso se torna inviável (benchmark mostra fator > 13.000× mais
lento que Union-Find para n = 16.000).

| Operação | Union-Find | BFS ingênuo |
|---|---|---|
| Union | O(α(n)) ≈ O(1) | O(1) (só adiciona aresta) |
| Connected | O(α(n)) ≈ O(1) | O(V + E) |
| Count | O(1) | O(V + E) |

---

### 7. KD-Tree 2D (fora da ementa)

**Arquivo:** `src/core/kdtree.h` / `kdtree.c`

**Como funciona:**
Extensão multidimensional de uma BST para espaços k-dimensionais. Neste projeto, k = 2:
cada tarefa é um ponto no plano `(exec_time_sec, priority)`.

A árvore alterna o **eixo de corte** a cada nível: nível par divide pelo eixo X
(exec_time), nível ímpar divide pelo eixo Y (priority). O nó corta o espaço ao meio:
elementos com X < corte vão à esquerda, X ≥ corte vão à direita.

**Busca de vizinho mais próximo:**
Desce recursivamente pela subárvore mais próxima do ponto de consulta. Antes de retornar,
verifica se a subárvore oposta pode conter um ponto mais próximo (poda por distância ao
hiperplano de corte). No melhor caso, poda a maioria das subárvores — O(log n).

**Personalização — k-NN com KHeap interno:**
A função `kdtree_k_nearest` mantém internamente um **heap máximo dos k melhores
candidatos** (KHeap). Durante a busca, substitui o candidato mais distante quando encontra
um mais próximo. Isso permite retornar os k vizinhos mais próximos em uma única passagem
pela árvore, sem armazenar todos os pontos em memória extra.

**Para que serve no sistema:**
- Vizinho mais próximo: "qual tarefa mais se parece com esta (mesma duração e prioridade)?"
- k-NN: base da **Operação Analítica 3 (detecção de outliers)**. Para uma tarefa suspeita,
  busca seus 8 vizinhos mais próximos e calcula o z-score do exec_time dela em relação à
  média dos vizinhos. Se |z| > 3,0, é classificada como outlier (atípica).

A distância usada é a **euclidiana ao quadrado** (evita `sqrt`, que é cara; a ordenação
relativa é idêntica).

**Contraparte ingênua:** BruteForceNN (`src/core/bruteforce_nn.h`)
Array de todos os pontos. Cada consulta computa a distância a **todos** os pontos e retorna
o menor — O(n) por consulta. Mesma distância, mesma resposta — validado pelo smoke test.

| Operação | KD-Tree | Força Bruta |
|---|---|---|
| Inserir | O(log n) médio | O(1) |
| Vizinho mais próximo | O(log n) médio | O(n) |
| k-NN | O(k log n) médio | O(n) |

Resultado real no benchmark (n = 16.000, 2.000 consultas k-NN): KD-Tree ~0.004ms por
consulta, força bruta ~0.12ms — fator 29× mais rápido.

---

## Estruturas que foram personalizadas/adaptadas

Três estruturas receberam adaptações específicas para o contexto hoteleiro, indo além da
implementação clássica do algoritmo:

### Heap — desempate por chegada (FIFO)
**O que é padrão:** o heap máximo simplesmente compara as prioridades numéricas.  
**O que foi adicionado:** quando duas tarefas têm a mesma prioridade, a de menor
`created_at` vem primeiro. Isso implementa o critério de **atendimento justo** (FIFO dentro
da mesma prioridade) — fundamental para o contexto hoteleiro onde hóspedes não podem
esperar indefinidamente por uma tarefa de mesma urgência que chegou depois.  
**Onde está no código:** função de comparação em `heap.c`, testada no `core_demo.c`.

### AVL Tree — chave composta de 4 campos
**O que é padrão:** AVL com chave inteira simples.  
**O que foi adicionado:** chave `(dept, priority, created_at, id)`. Isso permite que a
mesma árvore sirva como índice multidimensional e responda a range queries filtradas por
departamento e prioridade sem varredura total. O 4º campo (`id`) é o desempate final que
garante unicidade — duas tarefas nunca têm a mesma chave composta, mesmo que os outros 3
campos coincidam.  
**Onde está no código:** `avl_tree.c`, função `compare_keys` e `avl_range_query`.

### KD-Tree — k-NN com heap interno (KHeap)
**O que é padrão:** KD-Tree só retorna o vizinho mais próximo (1-NN).  
**O que foi adicionado:** `kdtree_k_nearest` mantém um heap máximo de tamanho k durante
a busca. A poda considera não apenas a distância ao vizinho mais próximo atual, mas a
distância ao **k-ésimo mais próximo** (a fronteira de candidatos). Isso torna a poda mais
agressiva e o k-NN mais eficiente do que fazer k chamadas independentes de 1-NN.  
**Por que foi necessário:** a Operação Analítica 3 precisa de k = 8 vizinhos para calcular
o z-score de outlier. Sem o k-NN nativo, seria preciso varrer todos os pontos.  
**Onde está no código:** `kdtree.c`, função `kdtree_k_nearest` com estrutura interna `KHeap`.

---

## As 5 restrições selecionadas

O enunciado exige exatamente **1 restrição por categoria**. As escolhidas foram:

---

### R2 — Memória: limite máximo da fila

**Categoria:** Memória  
**Configuração:** `restriction.r2_max_queue_size = 2000`

**O que simula:**
Um sistema de gerenciamento de tarefas em produção não pode crescer indefinidamente na
memória. A restrição impõe um teto: se a fila de um departamento atingir o limite, novas
tarefas são **descartadas** em vez de enfileiradas.

**Como funciona no código:**
`AssignmentEngine::submitTask()` verifica `heap_size(heaps_[dept]) >= memory_limit_` antes
de aceitar a tarefa. Se o teto foi atingido, incrementa `dropped_` e descarta.

**Teste de restrição (restriction_tests.exe):**
Submete 5.000 tarefas com teto = 500. Resultado esperado: ~4.500 descartadas, fila máxima
= 500. Demonstra que o sistema não estoura a memória mas perde tarefas sob carga.

**Discussão para o relatório:**
Estratégias alternativas ao descarte simples: (a) descarte por menor prioridade (PQ
com remoção do fundo — mais caro), (b) back-pressure (bloquear o gerador). O descarte
simples foi escolhido por ser O(1) e sem impacto nas estruturas já cheias.

---

### R9 — Processamento: multiplicador de carga em horário de pico

**Categoria:** Processamento  
**Configuração:** `restriction.r9_peak_multiplier = 4.0`

**O que simula:**
Em horários de pico (check-in/check-out em hotéis, 8h–10h e 14h–16h), a taxa de chegada
de tarefas pode ser 4× maior que a média. O teste verifica como o sistema se comporta sob
essa sobrecarga.

**Como funciona no código:**
`Restrictions::applyPeakLoad` gera um burst de `multiplier × base_tasks` tarefas em
sequência rápida, submetidas ao engine sem pausa entre elas. O teste mede o pico máximo
da fila antes e depois do burst.

**Teste de restrição:**
Fila de base ~ 8 tarefas. Após burst de 4×: pico ~ 150 tarefas. Demonstra que as
estruturas suportam o pico sem crash e a fila drena após o burst passar.

**Discussão para o relatório:**
O heap por departamento absorve o burst mantendo a ordem de prioridade. A Hash Table e
o Cuckoo não degradam com o volume extra (O(1) de inserção). A AVL cresce em O(log n)
por inserção — monitorar a altura durante o burst confirma a propriedade de balanceamento.

---

### R12 — Latência: simulação de banco de dados lento

**Categoria:** Latência  
**Configuração:** `restriction.r12_db_latency_ms = 500`

**O que simula:**
Sistemas reais "persistem" tarefas concluídas em banco de dados. Se o banco estiver
sobrecarregado, cada operação de escrita pode ter centenas de milissegundos de latência.
A restrição injeta um `sleep` real no caminho de conclusão de tarefa.

**Como funciona no código:**
`Restrictions::simulateDbLatency(ms)` chama `std::this_thread::sleep_for` com o delay
configurado. O teste executa 6 conclusões com delay de 100ms cada e mede o tempo total
real — deve ser ≥ 600ms, confirmando que o delay é real e não otimizado pelo compilador.

**Teste de restrição:**
6 × 100ms = tempo real medido ~ 665ms (overhead de thread + sistema operacional).

**Discussão para o relatório:**
A latência de banco é um gargalo externo às estruturas de dados — as estruturas em si
permanecem rápidas (O(1)–O(log n)) mas o throughput total do sistema é limitado pela
latência de I/O. Isso justifica o uso de sistemas de buffer/fila (como o heap) para
desacoplar a taxa de chegada da taxa de persistência.

---

### R18 — Dados: corrupção e tratamento

**Categoria:** Dados  
**Configuração:** `restriction.r18_corruption_rate = 0.10` (10% das tarefas)

**O que simula:**
Dados do mundo real chegam corrompidos: prioridade inválida (fora de 1–5), tempo de
execução impossível (negativo ou zero), campos ausentes. O sistema precisa detectar e
tratar esses casos antes de inserir nas estruturas.

**Como funciona no código:**
Durante a geração (`DataGenerator::generate`), tarefas corrompidas recebem `priority = 0`
e `exec_time_sec = -1` (valores impossíveis). O módulo `DataTreatment`
(`src/engine/data_treatment.hpp`) aplica uma das 3 estratégias:

| Estratégia | O que faz |
|---|---|
| **DISCARD** | Descarta a tarefa corrompida completamente |
| **CORRECT** | Substitui pelos valores padrão (priority=3, exec=180s) |
| **QUARANTINE** | Move para uma lista separada para análise manual |

A detecção é baseada em conteúdo: `isValid()` verifica se `priority ∈ [1,5]` e
`exec_time_sec > 0`. Não há falsos positivos com dados limpos (testado).

**Teste de restrição:**
10.000 tarefas com 10% de corrupção = ~1.000 corrompidas. As 3 estratégias são
comparadas: detecção = 100%, falsos positivos = 0.

**Discussão para o relatório:**
A escolha de estratégia depende do contexto: DISCARD é simples mas perde dados; CORRECT
mantém o fluxo mas introduz valores artificiais; QUARANTINE é a mais segura para auditoria.
O projeto implementa as 3 para permitir comparação no relatório.

---

### R21 — Algorítmica/Estrutural: degradação de AVL para índice linear

**Categoria:** Algorítmica/Estrutural  
**Configuração:** `restriction.r21_use_naive_index = true`

**O que simula:**
Cenário onde, por decisão de engenharia (limite de memória, simplicidade de implementação,
requisito de compatibilidade), o sistema é forçado a usar o índice mais simples em vez
do otimizado. Isso degrada o desempenho analítico do sistema.

**Como funciona no código:**
`AssignmentEngine::setUseNaiveIndex(true)` faz a função `rangeQuery()` rotear para
`linear_range_query()` em vez de `avl_range_query()`. Ambas respondem a mesma pergunta
("tarefas do departamento X com prioridade em [pmin, pmax]") e produzem os mesmos
resultados — a diferença é apenas o tempo.

O LinearIndex é mantido em paralelo com a AVL durante toda a simulação (ambas são
alimentadas pelas mesmas inserções/remoções), permitindo a troca sem perda de dados.

**Teste de restrição:**
16.000 tarefas, 3.000 consultas de range:
- AVL: ~0.021ms por consulta
- LinearIndex: ~0.091ms por consulta
- Fator: **4,3× mais lento** com resultados idênticos (soma das prioridades igual para
  todas as 3.000 consultas — validação de correção inclusa no teste).

**Por que esta comparação é válida (exigência do enunciado):**
AVL e LinearIndex resolvem **exatamente o mesmo problema** (range query com filtro por
departamento e faixa de prioridade). Não se compara propósitos diferentes, o que tornaria
o benchmark inválido metodologicamente.

---

## Tabela-resumo: todas as estruturas e seus pares

| Estrutura avançada | Tipo | Baseline ingênuo | Problema comum | Ganho medido |
|---|---|---|---|---|
| **Heap binário** | Ementa | Varredura linear | Fila de prioridade | O(n log n) vs O(n²) |
| **Hash Table** | Ementa | — | Lookup por ID | — |
| **Cuckoo Hashing** | Fora da ementa | Hash Table | Lookup por ID | O(1) pior caso garantido |
| **AVL Tree** | Ementa | LinearIndex | Range query | 4,3× (16k tarefas) |
| **Union-Find** | Fora da ementa | BFS do zero | Conectividade | > 13.000× (16k nós) |
| **KD-Tree 2D** | Fora da ementa | Força bruta | Vizinho mais próximo | 29× (16k pontos) |

---

## As 3 operações analíticas adicionais

Além de inserir/remover/buscar (que o enunciado já exige), o sistema implementa:

| # | Operação | Estrutura usada | O que produz |
|---|---|---|---|
| 1 | Estatística por departamento | Varredura única | Média e desvio padrão do exec_time, histograma de prioridades. Tarefas corrompidas são descartadas da análise. |
| 2 | Previsão de chegadas (média móvel) | TrendForecaster | Conta chegadas por hora por departamento e calcula SMA (Simple Moving Average) com janela configurável. Estima a chegada da próxima hora. |
| 3 | Detecção de outliers via k-NN | KD-Tree | Para cada tarefa suspeita, busca os 8 vizinhos mais próximos no espaço (exec_time × priority), calcula o z-score e classifica como outlier se \|z\| > 3,0. |
