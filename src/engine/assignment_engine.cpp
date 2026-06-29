#include "assignment_engine.hpp"

#include <string>
#include <cmath>

AssignmentEngine::AssignmentEngine(const ConfigLoader& cfg,
                                   int originalTaskCount, int capacity)
    : hash_(nullptr), cuckoo_(nullptr), avl_(nullptr), sl_(nullptr),
      linear_(nullptr), uf_(nullptr), edgelist_(nullptr), kd_(nullptr), bf_(nullptr),
      original_count_(originalTaskCount),
      capacity_(capacity),
      next_child_id_(originalTaskCount),
      memory_limit_(0),
      waitAdmissions_(0),
      totalWaitTimeSec_(0.0),
      maxWaitTimeSec_(0.0),
      use_naive_index_(false),
      use_skip_index_(false),
      rng_(12345),
      childExec_(60, 480) {

    if (capacity_ < originalTaskCount + 1) {
        capacity_ = originalTaskCount + 1; /* garante espaco p/ ao menos 1 filha */
    }

    /* Uma fila de prioridade (heap) por departamento. */
    for (int d = 0; d < DEPT_COUNT; d++) {
        heaps_[d] = heap_create(64);
    }

    /* Indices dimensionados pela capacidade total de tarefas. O nº de
     * buckets do hash usa ~capacity para manter fator de carga baixo. */
    hash_      = hash_table_create(capacity_ > 8 ? capacity_ : 8);
    cuckoo_    = cuckoo_create(capacity_ > 8 ? capacity_ : 8);
    avl_       = avl_create();
    sl_        = skiplist_create();
    linear_    = linear_create(capacity_ > 8 ? capacity_ : 8);
    uf_        = uf_create(capacity_);
    edgelist_  = nc_create(capacity_);
    kd_        = kdtree_create();
    bf_        = bfnn_create(capacity_ > 8 ? capacity_ : 8);

    spawn_.loadFromConfig(cfg);

    /* Cria os funcionarios: ids globais sequenciais, agrupados por depto.
     * Cada um comeca livre, entrando na lista de livres do seu depto. */
    int empId = 0;
    for (int d = 0; d < DEPT_COUNT; d++) {
        std::string chave = std::string("employees.") + department_name((Department)d);
        int n = cfg.getInt(chave, 1);
        if (n < 1) n = 1;
        emp_per_dept_[d] = n;
        for (int k = 0; k < n; k++) {
            Employee* e = employee_create(empId, (Department)d);
            employees_.push_back(e);
            freeByDept_[d].push_back(empId);
            empId++;
        }
    }
}

AssignmentEngine::~AssignmentEngine() {
    /* Unico ponto que libera as Task* (Secao 12). */
    for (Task* t : owned_) {
        task_destroy(t);
    }
    for (Employee* e : employees_) {
        employee_destroy(e);
    }
    for (int d = 0; d < DEPT_COUNT; d++) {
        heap_destroy(heaps_[d]);
    }
    hash_table_destroy(hash_);
    cuckoo_destroy(cuckoo_);
    avl_destroy(avl_);
    skiplist_destroy(sl_);
    linear_destroy(linear_);
    uf_destroy(uf_);
    nc_destroy(edgelist_);
    kdtree_destroy(kd_);
    bfnn_destroy(bf_);
}

void AssignmentEngine::indexInsert(Task* t) {
    /* Fila de pendentes do depto. */
    heap_push(heaps_[t->department], t);
    /* Indices "vivos" (consultaveis enquanto a tarefa existe). */
    hash_table_put(hash_, t->id, t);
    cuckoo_put(cuckoo_, t->id, t);
    avl_insert(avl_, t);
    skiplist_insert(sl_, t);
    linear_insert(linear_, t);
    /* Indice 2D historico (nao removido na conclusao - serve de base
     * para deteccao de outliers sobre todo o fluxo ja visto). */
    kdtree_insert(kd_, t);
    bfnn_insert(bf_, t);
}

void AssignmentEngine::indexRemoveLive(Task* t) {
    /* Remove apenas dos indices de tarefas VIVAS. NAO mexe no heap
     * (a tarefa ja saiu da fila ao ser designada), nem no indice 2D
     * historico, nem no union-find (a cadeia de lineage e permanente). */
    hash_table_remove(hash_, t->id);
    cuckoo_remove(cuckoo_, t->id);
    avl_remove(avl_, t->department, t->priority, t->created_at, t->id);
    skiplist_remove(sl_, t->department, t->priority, t->created_at, t->id);
    linear_remove(linear_, t->id);
}

void AssignmentEngine::submitTask(Task* t, double currentTime) {
    if (t == nullptr) {
        return;
    }
    owned_.push_back(t);

    /* R2: se o heap do depto atingiu o teto, a tarefa vai para a fila de
     * espera (nao e descartada). Quando o heap abrir espaco, drainWaitQueues
     * a admite e registra o tempo que ficou esperando. */
    if (memory_limit_ > 0 &&
        heap_size(heaps_[t->department]) >= memory_limit_) {
        waitQueues_[t->department].push_back({t, currentTime});
        return;
    }
    indexInsert(t);
}

int AssignmentEngine::drainWaitQueues(double currentTime) {
    int admitted = 0;
    for (int d = 0; d < DEPT_COUNT; d++) {
        while (!waitQueues_[d].empty() &&
               (memory_limit_ == 0 ||
                heap_size(heaps_[d]) < memory_limit_)) {
            WaitEntry we = waitQueues_[d].front();
            waitQueues_[d].pop_front();
            double espera = currentTime - we.entered_at;
            totalWaitTimeSec_ += espera;
            if (espera > maxWaitTimeSec_) maxWaitTimeSec_ = espera;
            waitAdmissions_++;
            indexInsert(we.task);
            admitted++;
        }
    }
    return admitted;
}

int AssignmentEngine::waitingCount() const {
    int total = 0;
    for (int d = 0; d < DEPT_COUNT; d++) {
        total += (int)waitQueues_[d].size();
    }
    return total;
}

long   AssignmentEngine::waitAdmissions() const { return waitAdmissions_; }
double AssignmentEngine::maxWaitTimeSec() const { return maxWaitTimeSec_; }
double AssignmentEngine::avgWaitTimeSec() const {
    return (waitAdmissions_ > 0) ? totalWaitTimeSec_ / waitAdmissions_ : 0.0;
}

std::vector<int> AssignmentEngine::assignAll() {
    std::vector<int> designadas;
    for (int d = 0; d < DEPT_COUNT; d++) {
        Heap* h = heaps_[d];
        /* Enquanto houver funcionario livre E tarefa pendente, designa a
         * mais urgente (topo do heap) ao proximo funcionario livre. */
        while (!freeByDept_[d].empty() && !heap_is_empty(h)) {
            Task* t = heap_pop(h);
            int empId = freeByDept_[d].back();
            freeByDept_[d].pop_back();

            Employee* e = employees_[empId];
            e->busy = 1;
            e->current_task_id = t->id;
            t->employee_id = empId;

            designadas.push_back(t->id);
        }
    }
    return designadas;
}

Task* AssignmentEngine::createChildTask(const Task* parent,
                                        Department target, double t) {
    int id = next_child_id_++;
    /* Tempo de execucao da filha: Uniforme[60,480] (igual ao dataset principal);
     * prioridade herdada do pai (cadeias tendem a manter urgencia). */
    int exec = childExec_(rng_);
    int prio = parent->priority;
    if (prio < 1) prio = 3; /* defensivo: pai corrompido nao contamina a filha */

    Task* c = task_create(id, target, prio, exec, t);
    if (c != nullptr) {
        c->parent_id = parent->id;
    }
    return c;
}

void AssignmentEngine::completeTask(int id, double completionTime,
                                    std::vector<int>* spawnedOut) {
    Task* t = hash_table_get(hash_, id);
    if (t == nullptr) {
        return; /* id desconhecido ou ja concluido */
    }

    /* Libera o funcionario que a executava. */
    int empId = t->employee_id;
    if (empId >= 0 && empId < (int)employees_.size()) {
        Employee* e = employees_[empId];
        e->busy = 0;
        e->current_task_id = -1;
        e->free_at = completionTime;
        freeByDept_[e->department].push_back(empId);
    }

    /* Sai dos indices de tarefas vivas. */
    indexRemoveLive(t);

    /* Eventual tarefa-filha (cadeia de geracao). */
    Department alvo;
    if (next_child_id_ < capacity_ &&
        spawn_.maybeSpawn(t->department, rng_, alvo)) {
        Task* filha = createChildTask(t, alvo, completionTime);
        if (filha != nullptr) {
            submitTask(filha);
            /* Registra a relacao pai->filha nas duas estruturas de lineage. */
            uf_union(uf_, t->id, filha->id);
            nc_add_edge(edgelist_, t->id, filha->id);
            if (spawnedOut != nullptr) {
                spawnedOut->push_back(filha->id);
            }
        }
    }
}

int AssignmentEngine::totalPending() const {
    int total = 0;
    for (int d = 0; d < DEPT_COUNT; d++) {
        total += heap_size(heaps_[d]);
    }
    return total;
}

int AssignmentEngine::rangeQuery(Department d, int pmin, int pmax,
                                 Task** out, int maxOut) const {
    /* R21: a flag decide qual indice ordenado responde. Os dois sao
     * mantidos identicos em paralelo, entao o RESULTADO e o mesmo; o que
     * muda e o CUSTO - AVL O(log n + k) vs linear O(n). */
    if (use_naive_index_)  return linear_range_query(linear_, d, pmin, pmax, out, maxOut);
    if (use_skip_index_)   return skiplist_range_query(sl_,    d, pmin, pmax, out, maxOut);
    return avl_range_query(avl_, d, pmin, pmax, out, maxOut);
}
