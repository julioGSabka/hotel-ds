#ifndef HOTEL_ASSIGNMENT_ENGINE_HPP
#define HOTEL_ASSIGNMENT_ENGINE_HPP

#include <vector>
#include <deque>
#include <random>
#include "config_loader.hpp"
#include "spawn_rules.hpp"

/* O nucleo e em C puro; os headers tem guarda extern "C", entao podemos
 * inclui-los direto. Agrupamos aqui para deixar explicito quais
 * estruturas o orquestrador coordena. */
extern "C" {
#include "../core/common.h"
#include "../core/task.h"
#include "../core/employee.h"
#include "../core/heap.h"
#include "../core/hash_table.h"
#include "../core/cuckoo_hash.h"
#include "../core/avl_tree.h"
#include "../core/linear_index.h"
#include "../core/union_find.h"
#include "../core/edgelist_bfs.h"
#include "../core/kdtree.h"
#include "../core/bruteforce_nn.h"
#include "../core/skip_list.h"
}

/* =============================================================
 *  assignment_engine.hpp - ORQUESTRADOR central.
 *
 *  E a unica classe que conhece todas as 9 estruturas de dados ao
 *  mesmo tempo e a UNICA dona da memoria das Task* (owned_): chama
 *  task_destroy no destrutor, e em nenhum outro lugar (ver Secao 12).
 *
 *  Como cada estrutura e usada:
 *   - Heap (1 por depto): fila de PENDENTES, ordena por prioridade.
 *   - HashTable: indice O(1) id -> Task* das tarefas vivas.
 *   - CuckooHash: indice paralelo (estrutura otimizada) p/ benchmark.
 *   - AVLTree: indice ordenado (depto,prioridade,horario) p/ range query.
 *   - LinearIndex: baseline ingenuo da AVL (restricao R21), mantido em
 *     paralelo para comparacao justa.
 *   - UnionFind: lineage (cadeias de tarefa-pai -> tarefa-filha).
 *   - EdgeListBFS: baseline ingenuo do union-find.
 *   - KDTree + BruteForceNN: indice 2D historico (tempo x prioridade)
 *     para deteccao de tarefas atipicas (operacao analitica 3).
 *
 *  Ciclo de vida de uma tarefa:
 *   submitTask -> (entra na fila do depto e em todos os indices)
 *   assignAll  -> (sai da fila para um funcionario livre)
 *   completeTask -> (libera o funcionario, sai dos indices "vivos",
 *                    pode gerar tarefa-filha). A Task* continua valida
 *                    (guardada em owned_ e no indice 2D historico) ate
 *                    o engine ser destruido.
 * ============================================================= */

class AssignmentEngine {
public:
    /* originalTaskCount: nº de tarefas do dataset (ids 0..N-1).
     * capacity: limite superior de ids (>= originalTaskCount + filhas).
     *           As tarefas-filhas recebem ids a partir de originalTaskCount
     *           e nunca passam de capacity-1 (ver Secao 12). */
    AssignmentEngine(const ConfigLoader& cfg, int originalTaskCount, int capacity);
    ~AssignmentEngine();

    /* Adota a posse da Task*, indexa-a e a coloca na fila do seu depto.
     * currentTime: instante simulado de chegada, usado para medir o tempo
     * de espera na fila de overflow (R2). Pode ser omitido (default 0). */
    void submitTask(Task* t, double currentTime = 0.0);

    /* Designa tarefas pendentes a funcionarios livres (a mais urgente de
     * cada depto primeiro). Retorna os ids designados nesta rodada. */
    std::vector<int> assignAll();

    /* Conclui a tarefa 'id' no instante 'completionTime': libera o
     * funcionario, remove dos indices vivos e, conforme as SpawnRules,
     * pode gerar uma tarefa-filha (cujo id eh adicionado a 'spawnedOut'
     * se nao for nulo). */
    void completeTask(int id, double completionTime,
                      std::vector<int>* spawnedOut = nullptr);

    /* --- restricoes integradas ao engine --- */

    /* R2 (Memoria): teto de tarefas pendentes POR departamento. 0 = sem
     * limite (padrao). Quando o heap de um depto atinge o teto, novas
     * tarefas vao para uma FILA DE ESPERA (overflow), nao sao descartadas.
     * Quando o heap abre espaco (uma tarefa e designada), a espera e drenada
     * automaticamente. O impacto e medido pelo tempo que cada tarefa passou
     * esperando antes de entrar nas estruturas de processamento. */
    void setMemoryLimit(int perDeptMax) { memory_limit_ = perDeptMax; }

    /* Drena a fila de espera para o heap dos deptos que tem espaco.
     * Deve ser chamado com o instante simulado atual para calcular
     * o tempo de espera de cada tarefa admitida. */
    int drainWaitQueues(double currentTime);

    /* Metricas da fila de espera (R2). */
    int    waitingCount()    const;           /* tarefas ainda em espera agora */
    int    waitingCountInDept(Department d) const {
        return (d >= 0 && d < DEPT_COUNT) ? (int)waitQueues_[d].size() : 0;
    }
    long   waitAdmissions()  const;
    double avgWaitTimeSec()  const;
    double maxWaitTimeSec()  const;

    /* Mantido por compatibilidade com o dashboard (sempre 0 agora). */
    int droppedByMemoryLimit() const { return 0; }

    /* R21 (Algoritmica): escolhe qual indice ordenado e o "oficial" para
     * as consultas por faixa — AVL (padrao), Skip List ou indice linear.
     * Os tres sao sempre mantidos em paralelo; as flags mudam qual responde. */
    void setUseNaiveIndex(bool b) { use_naive_index_ = b; if (b) use_skip_index_ = false; }
    void setUseSkipIndex(bool b)  { use_skip_index_  = b; if (b) use_naive_index_ = false; }
    bool usingNaiveIndex() const { return use_naive_index_; }
    bool usingSkipIndex()  const { return use_skip_index_; }

    /* Consulta por faixa roteada conforme a flag R21. Retorna quantas
     * tarefas foram copiadas em out[] (ate maxOut). */
    int  rangeQuery(Department d, int pmin, int pmax,
                    Task** out, int maxOut) const;

    /* --- acessores p/ o loop de simulacao, estatisticas e benchmark --- */
    HashTable*       taskIndex()    const { return hash_; }
    AVLTree*         orderedIndex() const { return avl_; }
    SkipList*        skipListIndex() const { return sl_; }
    KDTree*          clusterIndex() const { return kd_; }
    UnionFind*       lineage()      const { return uf_; }
    EdgeListBFS*     edgelistIndex()   const { return edgelist_; }

    int pendingCount(Department d) const { return heap_size(heaps_[d]); }
    int totalPending() const;
    int freeEmployees(Department d) const { return (int)freeByDept_[d].size(); }
    int totalEmployees() const { return (int)employees_.size(); }
    int employeesInDept(Department d) const {
        return (d >= 0 && d < DEPT_COUNT) ? emp_per_dept_[d] : 0;
    }
    /* Prioridade da tarefa mais urgente pendente no depto (-1 se vazio). */
    int topPendingPriority(Department d) const {
        Task* t = heap_peek(heaps_[d]);
        return t ? t->priority : -1;
    }

    int  originalCount() const { return original_count_; }
    int  spawnedCount() const { return next_child_id_ - original_count_; }
    const std::vector<Task*>& ownedTasks() const { return owned_; }

private:
    void  indexInsert(Task* t);        /* poe em todos os indices + fila */
    void  indexRemoveLive(Task* t);    /* tira dos indices "vivos" */
    Task* createChildTask(const Task* parent, Department target, double t);

    /* estruturas do nucleo (uma fila por depto) */
    Heap*            heaps_[DEPT_COUNT];
    HashTable*       hash_;
    CuckooHash*      cuckoo_;
    AVLTree*         avl_;
    SkipList*        sl_;
    LinearIndex*     linear_;
    UnionFind*       uf_;
    EdgeListBFS*     edgelist_;
    KDTree*          kd_;
    BruteForceNN*    bf_;

    /* funcionarios: vetor global indexado por id + lista de livres por depto */
    std::vector<Employee*> employees_;
    std::vector<int>       freeByDept_[DEPT_COUNT];
    int                    emp_per_dept_[DEPT_COUNT]; /* total de funcionarios por depto */

    std::vector<Task*> owned_;   /* unica dona da memoria das Task* */
    int original_count_;
    int capacity_;
    int next_child_id_;

    /* R2: fila de espera por depto quando o heap esta cheio */
    struct WaitEntry { Task* task; double entered_at; };
    std::deque<WaitEntry> waitQueues_[DEPT_COUNT];
    int    memory_limit_;        /* teto do heap por depto (0 = ilimitado) */
    long   waitAdmissions_;      /* total de tarefas que passaram pela espera */
    double totalWaitTimeSec_;    /* soma dos tempos de espera (seg. simulados) */
    double maxWaitTimeSec_;      /* maior espera individual */

    bool use_naive_index_;   /* R21: usar indice linear no lugar da AVL */
    bool use_skip_index_;    /* usar skip list no lugar da AVL */

    SpawnRules   spawn_;
    std::mt19937 rng_;
    std::uniform_int_distribution<int> childExec_;
};

#endif /* HOTEL_ASSIGNMENT_ENGINE_HPP */
