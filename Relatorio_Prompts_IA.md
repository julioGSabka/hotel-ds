# Registro de prompts de IA — Sistema de Gestão de Tarefas Hoteleiras

> **Para que serve este documento:** o enunciado exige a documentação do uso de IA generativa, com os prompts usados e o link das conversas. Este arquivo reúne os **prompts que definiram o projeto** — concepção, arquitetura, estruturação e metodologia de testes — em ordem cronológica e agrupados por tema.
>
> **Ferramenta de IA:** Claude (claude.ai / Claude Code).
>
> **Critério de seleção:** Foram mantidos os prompts de direção e decisão do projeto. Mensagens de depuração de build, correções pontuai e confirmações curtas ("pode seguir", "feito") foram omitidas por não agregarem contexto. Os textos estão reproduzidos **na íntegra, como foram escritos** (inclusive a grafia original).

---

## 1. Concepção e base do projeto

**[2026-06-20]**
> Com base no [`CONTEXTO_PROJETO.md`](CONTEXTO_PROJETO.md) do projeto desenvolva seguindo as instruçoes, de forma clara, código pode ser em portugues, para soar mais natural, devido a ser um projeto de aprendizado para estrutura de dados,

**[2026-06-20]** — sobre a interface
> Vamos trabalhar na GUI, pensei melhor e quero que voce a desenvolva da forma mais simples possivel, contendo o necessario, para facilitar a apresnetação e escrita do relatorio. Pode mudar ate as ferramentas planejadas para desenvolve-la (sem fugir de c ou c++)

---

## 2. Simplificação, clean code e documentação de apoio

**[2026-06-20]** — geração de dados sintéticos e comportamento da demo
> Entendi o formato da geração dos dados sinetticos, mas se fosse possivel simplificar a estrategia para faiclitar a apresnetção e cosntrução do relatorio seria fundamental. Sem perder e claro as cracteristcas princiapis de funcioanmento. Quanto a questão da lavanderia entendi o ponto. Mas gostaria que ao rodar a demo, ela permancesse ate todas as tarefas serem finalizadas.

**[2026-06-20]** — documento de apoio das estruturas e restrições
> Faça o doucmento de apoio que você mencionou antes, e me explique cada uma das etsruturas de dados utilizadas, como funcionamm, para que serevm, a diferença entre saus contrpartes. E qual estrutura foi aprimorada/personalziadas para meu caso especifico. Faça o mesmo para as retsições selecioandas.

**[2026-06-20]** — empacotamento e clean code
> Sensacional. Agora ultima coisa antes de preparamos um arquivo compactado do projeto para enviar para outros computadores, criar um arquivo com instruçoes de instalaçao e uso e arquivo para instalar tudo automaticmanete. E possivel simplificar alguma outra estrutura do codigo, aplicar clean code, para faiclitar o entendiemnto, explicação e contrução do relatorio. Questione para mim antes de reliaza rqualquer ação dessas para avalair se pode ou não simplificar.

---

## 3. Decisões conceituais sobre as restrições

**[2026-06-21]** — correção de modelagem de R2 e R12
> Quanto a restrição R2 o ideal não deveria ser deixá-las em espera e medir o impacto dessa espera no processo em vez de descartá-las, dado que sem a limitação elas entrariam igual na estrutura. Sobre R12 a restrição se refere ao banco de dados de entrada, não ao banco gerado na conclusão das tarefas.

---

## 4. Funcionalidades estruturais

**[2026-06-27]** — geração de tarefas-filhas múltiplas por departamento
> Estudando o código para a escrita do relatório, identifiquei um problema. Não é possível gerar diferentes tipos de tarefas filhas para um mesmo departamento. Por exemplo, serviço de quarto não consegue gerar tarefas tanto para lavanderia, cozinha e limpeza, cada uma com sua probabilidade. Modifique isso de forma que um mesmo departamento possa gerar tarefas filhas para diferentes departamentos, porém apenas uma tarefa filha por tarefa, a fim de evitar crescimento exagerado de tarefas.

**[2026-06-27]** — dashboard com biblioteca (avaliação de alternativa)
> Se a dashboard fosse feita com o uso de alguma biblioteca, o código ficaria consideravelmente mais simples, tanto na questão de explicitar quanto no sentido de codar e implementar? Se sim, sugira uma opção alternativa ao método atual e uma ideia do quão mais simples seria.

**[2026-06-27]** — ferramenta de geração de gráficos
> Preciso de uma ferramenta para gerar gráficos dos dados estáticos das ferramentas. Pode usar bibliotecas externas para isso; busque fazer isso da forma mais simples possível. Implemente nos benchmarks e nos testes de restrição. Os gráficos gerados devem ir para uma pasta específica. Antes de implementar, me questione quais métricas e métodos estáticos vão ser implementados e plotados e de que forma.

---

## 5. Metodologia de benchmark e métricas

**[2026-06-27]** — definição das métricas do benchmark
> O benchmark deve levar em conta esses parâmetros, quando aplicável:
> Tempo de Inserção: Mede quanto tempo uma estrutura leva para adicionar um novo elemento.
> Tempo de Remoção: Mede a eficiência na eliminação de um elemento.
> Tempo de Busca: Avalia a rapidez na recuperação de um dado específico.
> Uso de Memória: Quantifica a quantidade de memória RAM utilizada pela estrutura.
> Taxa de Colisões (para tabelas hash): Mede a frequência de colisões e a eficiência da estratégia de resolução.
> Tempo Médio de Consulta: Média de tempo necessário para acessar um elemento aleatório.
> Escalabilidade: Teste do desempenho conforme o tamanho do dataset aumenta.
> Latência Média: Tempo médio de resposta em operações combinadas (inserção, busca e remoção).
> Complexidade Assintótica Real: Comparação prática entre o desempenho real e a complexidade teórica do algoritmo.


**[2026-06-28]** — revisão geral do sistema de benchmark
> O código de benchmark precisa de algumas alterações. Ele não exibe a comparação entre a Hashtable e a CuckooHash no log do terminal. O log do terminal também não mostra a comparação da SkipList junto com a AVL Tree e LinearIndex. Remova o bench de findmax; a estrutura para compará-lo é muito semelhante a outras abordagens, sendo uma comparação injusta. Além disso, o log precisa ser mais completo e detalhado, para facilitar a compreensão e exibir melhor os dados. Outra deficiência é ser executado apenas uma vez. Para uma métrica mais realista, o benchmark deve ser realizado pelo menos 5/10 vezes com cada quantidade de dados para tirar valores médios das execuções mais confiáveis.

---

## 6. Metodologia dos testes de restrição (medições confiáveis)

**[2026-06-28]** — R2 (Memória)
> Verifique se o teste de restrição R2 está se aplicando a apenas um departamento e se a análise de tempo médio e máximo está contemplando o todo do sistema. Modifique o teste para ser repetido várias vezes a fim de se obter valores médios confiáveis de simulação. Ajuste também o gráfico dessa restrição para condizer com o teste elaborado. Além disso, o log no terminal dessa restriçao deve ser mais descritivo e detalhado.

**[2026-06-28]** — R9 (Processamento)
> Modificar a restrição R9; ela deve trazer uma medida de tempo sobre o quanto o multiplicador de pico impacta no tempo de tratamento da fila, além da diferença no número de tarefas e de tarefas pendentes na fila. Além disso, deve executar o teste repetidas vezes (10) para obter diferentes dados e tirar valores médios. Em relação aos gráficos da restrição R9, adicionar o gráfico de tempo. Além disso, o log no terminal deve ser mais descritivo e detalhado.

**[2026-06-28]** — R12 (Latência)
> Sobre a restrição R12, aplique-a à simulação normal do hotel, não apenas a um departamento específico, porém com menos dados em torno de 2000. Comparando com e sem a inserção de latência de 50 ms após a conclusão de cada tarefa. Repita esse teste várias vezes para ter uma métrica de dados confiáveis. Ajuste os gráficos para se encaixarem às modificações do teste. Além disso, o log no terminal deve ser mais descritivo e detalhado.

**[2026-06-28]** — R21 (Algorítmica)
> Em relação à restrição R21, o teste deve ser executado repetidas vezes para se obter valores médios de eficiência da diferença temporal. Ajuste também o gráfico dessa restrição para condizer com o teste elaborado. Além disso, o log no terminal deve ser mais descritivo e detalhado.
