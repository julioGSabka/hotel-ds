#include "benchmark_runner.hpp"

#include <chrono>
#include <fstream>
#include <cstdio>

extern "C" {
#include "../core/heap.h"
#include "../core/hash_table.h"
#include "../core/cuckoo_hash.h"
#include "../core/avl_tree.h"
#include "../core/skip_list.h"
#include "../core/linear_index.h"
#include "../core/union_find.h"
#include "../core/naive_components.h"
#include "../core/kdtree.h"
#include "../core/bruteforce_nn.h"
}

using Clock = std::chrono::high_resolution_clock;

/* Milissegundos decorridos desde t0. */
static double ms_desde(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

/* "Ralo" volatil: acumula resultados das consultas para impedir que o
 * compilador elimine o trabalho medido como codigo morto. */
static volatile long g_sink = 0;

BenchmarkRunner::BenchmarkRunner(unsigned seed) : rng_(seed) {}

std::vector<Task*> BenchmarkRunner::makePool(int n) {
    std::vector<Task*> pool;
    pool.reserve((size_t)n);
    std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);
    std::uniform_int_distribution<int> prioD(1, 5);
    std::uniform_int_distribution<int> execD(10, 600);
    for (int i = 0; i < n; i++) {
        Task* t = task_create(i, (Department)deptD(rng_), prioD(rng_),
                              execD(rng_), (double)i);
        pool.push_back(t);
    }
    return pool;
}

/* Monta e adiciona uma linha de resultado. */
static void emite(std::vector<BenchmarkRow>& out, const char* pair,
                  const char* structure, const char* role, int n, long ops,
                  double insert_ms, double remove_ms, double query_ms,
                  double memory_kb, double collision_rate) {
    BenchmarkRow r;
    r.pair = pair;
    r.structure = structure;
    r.role = role;
    r.n = n;
    r.ops = ops;
    r.insert_ms = insert_ms;
    r.remove_ms = remove_ms;
    r.query_ms = query_ms;
    r.query_us_op = (ops > 0) ? (query_ms * 1000.0 / (double)ops) : 0.0;
    r.memory_kb = memory_kb;
    r.collision_rate = collision_rate;
    out.push_back(r);
}

/* ---------- lookup: hash_table vs cuckoo_hash ---------- */
void BenchmarkRunner::benchLookup(int n, int q, std::vector<BenchmarkRow>& out,
                                  const std::vector<Task*>& pool) {
    std::uniform_int_distribution<int> idD(0, n - 1);

    /* hash table (encadeamento) */
    HashTable* ht = hash_table_create(n > 8 ? n : 8);
    Clock::time_point t0 = Clock::now();
    for (int i = 0; i < n; i++) hash_table_put(ht, pool[i]->id, pool[i]);
    double b_ht = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) {
        Task* t = hash_table_get(ht, idD(rng_));
        if (t) g_sink += t->priority;
    }
    double qy_ht = ms_desde(t0);
    t0 = Clock::now();
    for (int i = 0; i < n; i++) hash_table_remove(ht, pool[i]->id);
    double rm_ht = ms_desde(t0);
    double coll_ht = (n > 0) ? (double)hash_table_collisions(ht) / n : 0.0;
    double mem_ht  = (double)n * 35.0 / 1024.0;  /* ~35 B/item (bucket ptr + chain node) */
    hash_table_destroy(ht);
    emite(out, "lookup", "hash_table", "avancada", n, q, b_ht, rm_ht, qy_ht, mem_ht, coll_ht);

    /* cuckoo hashing (otimizada) */
    CuckooHash* ck = cuckoo_create(n > 8 ? n : 8);
    t0 = Clock::now();
    for (int i = 0; i < n; i++) cuckoo_put(ck, pool[i]->id, pool[i]);
    double b_ck = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) {
        Task* t = cuckoo_get(ck, idD(rng_));
        if (t) g_sink += t->priority;
    }
    double qy_ck = ms_desde(t0);
    t0 = Clock::now();
    for (int i = 0; i < n; i++) cuckoo_remove(ck, pool[i]->id);
    double rm_ck = ms_desde(t0);
    double rehash_ck = (double)cuckoo_rehashes(ck);  /* contagem absoluta de rehashes */
    double mem_ck = (double)n * 40.0 / 1024.0;       /* ~40 B/item (duas tabelas, sem chain) */
    cuckoo_destroy(ck);
    emite(out, "lookup", "cuckoo_hash", "avancada", n, q, b_ck, rm_ck, qy_ck, mem_ck, rehash_ck);
}

/* ---------- range: avl_tree vs linear_index ---------- */
void BenchmarkRunner::benchRange(int n, int q, std::vector<BenchmarkRow>& out,
                                 const std::vector<Task*>& pool) {
    std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);
    std::vector<Task*> buf((size_t)n);

    /* AVL */
    AVLTree* avl = avl_create();
    Clock::time_point t0 = Clock::now();
    for (int i = 0; i < n; i++) avl_insert(avl, pool[i]);
    double b_avl = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) {
        int got = avl_range_query(avl, (Department)deptD(rng_), 3, 5, buf.data(), n);
        g_sink += got;
    }
    double qy_avl = ms_desde(t0);
    t0 = Clock::now();
    for (int i = 0; i < n; i++)
        avl_remove(avl, pool[i]->department, pool[i]->priority, pool[i]->created_at, pool[i]->id);
    double rm_avl = ms_desde(t0);
    avl_destroy(avl);
    double mem_avl = (double)n * 56.0 / 1024.0;  /* ~56 B/node (ptrs + campos + balance) */
    emite(out, "range", "avl_tree", "avancada", n, q, b_avl, rm_avl, qy_avl, mem_avl, 0.0);

    /* indice linear ingenuo (R21) */
    LinearIndex* lin = linear_create(n > 8 ? n : 8);
    t0 = Clock::now();
    for (int i = 0; i < n; i++) linear_insert(lin, pool[i]);
    double b_lin = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) {
        int got = linear_range_query(lin, (Department)deptD(rng_), 3, 5, buf.data(), n);
        g_sink += got;
    }
    double qy_lin = ms_desde(t0);
    t0 = Clock::now();
    for (int i = 0; i < n; i++) linear_remove(lin, pool[i]->id);
    double rm_lin = ms_desde(t0);
    linear_destroy(lin);
    double mem_lin = (double)n * 24.0 / 1024.0;  /* ~24 B/slot (id + dept + prio + ptr) */
    emite(out, "range", "linear_index", "ingenua", n, q, b_lin, rm_lin, qy_lin, mem_lin, 0.0);

    /* Skip List — O(log n) esperado, ideia base diferente da AVL */
    SkipList* sl = skiplist_create();
    t0 = Clock::now();
    for (int i = 0; i < n; i++) skiplist_insert(sl, pool[i]);
    double b_sl = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) {
        int got = skiplist_range_query(sl, (Department)deptD(rng_), 3, 5, buf.data(), n);
        g_sink += got;
    }
    double qy_sl = ms_desde(t0);
    t0 = Clock::now();
    for (int i = 0; i < n; i++)
        skiplist_remove(sl, pool[i]->department, pool[i]->priority,
                        pool[i]->created_at, pool[i]->id);
    double rm_sl = ms_desde(t0);
    skiplist_destroy(sl);
    double mem_sl = (double)n * 52.0 / 1024.0; /* ~52 B/no: 36B base + 2 ptrs medio x 8B */
    emite(out, "range", "skip_list", "avancada", n, q, b_sl, rm_sl, qy_sl, mem_sl, 0.0);
}

/* ---------- connectivity: union_find vs naive_components ---------- */
void BenchmarkRunner::benchConnectivity(int n, int q,
                                        std::vector<BenchmarkRow>& out) {
    std::uniform_int_distribution<int> nodeD(0, n - 1);
    /* mesmo conjunto de arestas para os dois (n/2 arestas aleatorias) */
    int numArestas = n / 2;
    std::vector<int> ea((size_t)numArestas), eb((size_t)numArestas);
    for (int i = 0; i < numArestas; i++) {
        ea[i] = nodeD(rng_);
        eb[i] = nodeD(rng_);
    }
    /* mesmas consultas para os dois */
    std::vector<int> qa((size_t)q), qb((size_t)q);
    for (int k = 0; k < q; k++) { qa[k] = nodeD(rng_); qb[k] = nodeD(rng_); }

    /* union-find */
    UnionFind* uf = uf_create(n);
    Clock::time_point t0 = Clock::now();
    for (int i = 0; i < numArestas; i++) uf_union(uf, ea[i], eb[i]);
    double b_uf = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) g_sink += uf_connected(uf, qa[k], qb[k]);
    double qy_uf = ms_desde(t0);
    uf_destroy(uf);
    double mem_uf = (double)n * 8.0 / 1024.0;  /* parent[] + rank[]: 2 * n * 4 B */
    emite(out, "connectivity", "union_find", "avancada", n, q, b_uf, 0.0, qy_uf, mem_uf, 0.0);

    /* componentes ingenuos (BFS a cada consulta) */
    NaiveComponents* nc = nc_create(n);
    t0 = Clock::now();
    for (int i = 0; i < numArestas; i++) nc_add_edge(nc, ea[i], eb[i]);
    double b_nc = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) g_sink += nc_connected(nc, qa[k], qb[k]);
    double qy_nc = ms_desde(t0);
    nc_destroy(nc);
    double mem_nc = (double)n * 32.0 / 1024.0;  /* lista de adj: no(16B) + aresta(16B) */
    emite(out, "connectivity", "naive_components", "ingenua", n, q, b_nc, 0.0, qy_nc, mem_nc, 0.0);
}

/* ---------- nearest: kdtree vs bruteforce_nn ---------- */
void BenchmarkRunner::benchNearest(int n, int q, std::vector<BenchmarkRow>& out,
                                   const std::vector<Task*>& pool) {
    std::uniform_real_distribution<double> xD(0.0, 600.0);
    std::uniform_real_distribution<double> yD(1.0, 5.0);
    std::vector<double> qx((size_t)q), qy((size_t)q);
    for (int k = 0; k < q; k++) { qx[k] = xD(rng_); qy[k] = yD(rng_); }

    /* KD-Tree */
    KDTree* kd = kdtree_create();
    Clock::time_point t0 = Clock::now();
    for (int i = 0; i < n; i++) kdtree_insert(kd, pool[i]);
    double b_kd = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) {
        double d = 0;
        Task* t = kdtree_nearest(kd, qx[k], qy[k], &d);
        if (t) g_sink += (long)d;
    }
    double qy_kd = ms_desde(t0);
    kdtree_destroy(kd);
    double mem_kd = (double)n * 56.0 / 1024.0;  /* ~56 B/node (ptrs + coords + eixo) */
    emite(out, "nearest", "kdtree", "avancada", n, q, b_kd, 0.0, qy_kd, mem_kd, 0.0);

    /* forca bruta */
    BruteForceNN* bf = bfnn_create(n > 8 ? n : 8);
    t0 = Clock::now();
    for (int i = 0; i < n; i++) bfnn_insert(bf, pool[i]);
    double b_bf = ms_desde(t0);
    t0 = Clock::now();
    for (int k = 0; k < q; k++) {
        double d = 0;
        Task* t = bfnn_nearest(bf, qx[k], qy[k], &d);
        if (t) g_sink += (long)d;
    }
    double qy_bf = ms_desde(t0);
    bfnn_destroy(bf);
    double mem_bf = (double)n * 24.0 / 1024.0;  /* ~24 B/entry (time + prio + ptr) */
    emite(out, "nearest", "bruteforce_nn", "ingenua", n, q, b_bf, 0.0, qy_bf, mem_bf, 0.0);
}

/* ---------- findmax: heap vs varredura linear ----------
 * Carga de "extrair maximo repetidamente" (uso classico de fila de
 * prioridade): drenar todos os n elementos em ordem. Heap: n pops em
 * O(log n) cada => O(n log n). Linear: a cada passo acha o maximo e o
 * remove => O(n^2). 'ops' = n (numero de extracoes). */
void BenchmarkRunner::benchFindMax(int n, std::vector<BenchmarkRow>& out,
                                   const std::vector<Task*>& pool) {
    /* heap (O(log n) por extracao = O(n log n) total) */
    Heap* h = heap_create(n > 1 ? n : 1);
    Clock::time_point t0 = Clock::now();
    for (int i = 0; i < n; i++) heap_push(h, pool[i]);
    double b_h = ms_desde(t0);
    t0 = Clock::now();
    while (!heap_is_empty(h)) {
        Task* t = heap_pop(h);
        g_sink += t->priority;
    }
    double qy_h = ms_desde(t0);  /* extracao = query + remove combinados */
    heap_destroy(h);
    double mem_h = (double)n * 8.0 / 1024.0;   /* vetor de ponteiros: n * 8 B */
    emite(out, "findmax", "heap", "avancada", n, n, b_h, qy_h, qy_h, mem_h, 0.0);

    /* varredura linear: copia para um vetor e extrai o maximo n vezes O(n^2) */
    std::vector<Task*> arr(pool.begin(), pool.end());
    int m = (int)arr.size();
    t0 = Clock::now();
    double b_lin = ms_desde(t0); /* "construir" e so ter o vetor: ~0 */
    t0 = Clock::now();
    while (m > 0) {
        int idx = heap_naive_find_max_index(arr.data(), m);
        g_sink += arr[idx]->priority;
        arr[idx] = arr[m - 1]; /* remove trocando pelo ultimo */
        m--;
    }
    double qy_lin = ms_desde(t0);
    double mem_lin = (double)n * 8.0 / 1024.0;  /* mesmo: vetor de ponteiros */
    emite(out, "findmax", "linear_scan", "ingenua", n, n, b_lin, qy_lin, qy_lin, mem_lin, 0.0);
}

std::vector<BenchmarkRow> BenchmarkRunner::run(const std::vector<int>& sizes,
                                               int queriesPerSize) {
    std::vector<BenchmarkRow> rows;
    for (int n : sizes) {
        if (n < 1) continue;
        std::printf("  [benchmark] n = %d ...\n", n);
        std::vector<Task*> pool = makePool(n);

        benchLookup(n, queriesPerSize, rows, pool);
        benchRange(n, queriesPerSize, rows, pool);
        benchConnectivity(n, queriesPerSize, rows);
        benchNearest(n, queriesPerSize, rows, pool);
        benchFindMax(n, rows, pool);

        for (Task* t : pool) task_destroy(t); /* o benchmark e dono do pool */
    }
    return rows;
}

bool BenchmarkRunner::writeCsv(const std::string& path,
                               const std::vector<BenchmarkRow>& rows) const {
    std::ofstream out(path);
    if (!out.is_open()) {
        return false;
    }
    out << "pair,structure,role,n,ops,insert_ms,remove_ms,query_ms,query_us_per_op,memory_kb,collision_rate\n";
    for (const auto& r : rows) {
        out << r.pair << ',' << r.structure << ',' << r.role << ','
            << r.n << ',' << r.ops << ','
            << r.insert_ms << ',' << r.remove_ms << ',' << r.query_ms << ','
            << r.query_us_op << ',' << r.memory_kb << ',' << r.collision_rate << '\n';
    }
    return true;
}
