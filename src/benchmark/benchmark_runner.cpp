#include "benchmark_runner.hpp"

#include <chrono>
#include <fstream>
#include <cstdio>
#include <cmath>
#include <algorithm>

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

static double ms_desde(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

/* "Ralo" volatil: impede que o compilador elimine o trabalho medido. */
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

static void emite(std::vector<BenchmarkRow>& out, const char* pair,
                  const char* structure, const char* role, int n, long ops,
                  double insert_ms, double remove_ms, double query_ms,
                  double memory_kb, double collision_rate) {
    BenchmarkRow r;
    r.pair           = pair;
    r.structure      = structure;
    r.role           = role;
    r.n              = n;
    r.ops            = ops;
    r.insert_ms      = insert_ms;
    r.remove_ms      = remove_ms;
    r.query_ms       = query_ms;
    r.query_us_op    = (ops > 0) ? (query_ms * 1000.0 / (double)ops) : 0.0;
    r.memory_kb      = memory_kb;
    r.collision_rate = collision_rate;
    out.push_back(r);
}

/* ============================================================
 * LOOKUP: hash_table vs cuckoo_hash
 * Cada rodada: insere N, consulta Q ids aleatorios, remove N.
 * Media de 'runs' rodadas para suavizar variancia de CPU/cache.
 * ============================================================ */
void BenchmarkRunner::benchLookup(int n, int q, int runs,
                                  std::vector<BenchmarkRow>& out,
                                  const std::vector<Task*>& pool) {
    std::uniform_int_distribution<int> idD(0, n - 1);
    double mem_ht = (double)n * 35.0 / 1024.0;   /* ~35 B/item (bucket ptr + chain) */
    double mem_ck = (double)n * 40.0 / 1024.0;   /* ~40 B/item (duas tabelas sem chain) */

    double sum_b_ht=0, sum_qy_ht=0, sum_rm_ht=0;
    double sum_b_ck=0, sum_qy_ck=0, sum_rm_ck=0;
    double coll_ht=0, rehash_ck=0;

    for (int r = 0; r < runs; r++) {
        /* hash_table (encadeamento) */
        HashTable* ht = hash_table_create(n > 8 ? n : 8);
        Clock::time_point t0 = Clock::now();
        for (int i = 0; i < n; i++) hash_table_put(ht, pool[i]->id, pool[i]);
        sum_b_ht += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) { Task* t = hash_table_get(ht, idD(rng_)); if (t) g_sink += t->priority; }
        sum_qy_ht += ms_desde(t0);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) hash_table_remove(ht, pool[i]->id);
        sum_rm_ht += ms_desde(t0);
        coll_ht = (n > 0) ? (double)hash_table_collisions(ht) / n : 0.0;
        hash_table_destroy(ht);

        /* cuckoo_hash */
        CuckooHash* ck = cuckoo_create(n > 8 ? n : 8);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) cuckoo_put(ck, pool[i]->id, pool[i]);
        sum_b_ck += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) { Task* t = cuckoo_get(ck, idD(rng_)); if (t) g_sink += t->priority; }
        sum_qy_ck += ms_desde(t0);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) cuckoo_remove(ck, pool[i]->id);
        sum_rm_ck += ms_desde(t0);
        rehash_ck = (n > 0) ? (double)cuckoo_kicks(ck) / n : 0.0;
        cuckoo_destroy(ck);
    }

    double avg_b_ht  = sum_b_ht  / runs, avg_qy_ht = sum_qy_ht / runs, avg_rm_ht = sum_rm_ht / runs;
    double avg_b_ck  = sum_b_ck  / runs, avg_qy_ck = sum_qy_ck / runs, avg_rm_ck = sum_rm_ck / runs;
    double us_ht     = (q > 0) ? avg_qy_ht * 1000.0 / q : 0.0;
    double us_ck     = (q > 0) ? avg_qy_ck * 1000.0 / q : 0.0;
    double ganho     = (us_ck > 0) ? us_ht / us_ck : 0.0;

    std::printf("  LOOKUP (busca por id | %d rodadas)\n", runs);
    std::printf("    %-14s  insert=%7.3fms  remove=%7.3fms  query=%7.3fms  (%6.3fus/op)  mem=%6.1fKB  col/item=%.3f\n",
                "hash_table:", avg_b_ht, avg_rm_ht, avg_qy_ht, us_ht, mem_ht, coll_ht);
    std::printf("    %-14s  insert=%7.3fms  remove=%7.3fms  query=%7.3fms  (%6.3fus/op)  mem=%6.1fKB  kicks/item=%.3f\n",
                "cuckoo_hash:", avg_b_ck, avg_rm_ck, avg_qy_ck, us_ck, mem_ck, rehash_ck);
    if (ganho >= 1.0)
        std::printf("    >> cuckoo_hash %.2fx mais RAPIDO na consulta que hash_table\n", ganho);
    else
        std::printf("    >> hash_table %.2fx mais RAPIDO na consulta que cuckoo_hash\n", (us_ck > 0 ? us_ck / us_ht : 0.0));

    emite(out, "lookup", "hash_table",  "avancada", n, q, avg_b_ht, avg_rm_ht, avg_qy_ht, mem_ht, coll_ht);
    emite(out, "lookup", "cuckoo_hash", "avancada", n, q, avg_b_ck, avg_rm_ck, avg_qy_ck, mem_ck, rehash_ck);
}

/* ============================================================
 * RANGE: avl_tree vs skip_list vs linear_index
 * Consulta por faixa de prioridade em um departamento.
 * ============================================================ */
void BenchmarkRunner::benchRange(int n, int q, int runs,
                                 std::vector<BenchmarkRow>& out,
                                 const std::vector<Task*>& pool) {
    std::uniform_int_distribution<int> deptD(0, DEPT_COUNT - 1);
    std::vector<Task*> buf((size_t)n);
    double mem_avl = (double)n * 56.0 / 1024.0;   /* ~56 B/node */
    double mem_sl  = (double)n * 52.0 / 1024.0;   /* ~52 B/node medio */
    double mem_lin = (double)n * 24.0 / 1024.0;   /* ~24 B/slot */

    double sum_b_avl=0, sum_qy_avl=0, sum_rm_avl=0;
    double sum_b_sl=0,  sum_qy_sl=0,  sum_rm_sl=0;
    double sum_b_lin=0, sum_qy_lin=0, sum_rm_lin=0;

    for (int r = 0; r < runs; r++) {
        /* AVL O(log n + k) */
        AVLTree* avl = avl_create();
        Clock::time_point t0 = Clock::now();
        for (int i = 0; i < n; i++) avl_insert(avl, pool[i]);
        sum_b_avl += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) { int got = avl_range_query(avl, (Department)deptD(rng_), 3, 5, buf.data(), n); g_sink += got; }
        sum_qy_avl += ms_desde(t0);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) avl_remove(avl, pool[i]->department, pool[i]->priority, pool[i]->created_at, pool[i]->id);
        sum_rm_avl += ms_desde(t0);
        avl_destroy(avl);

        /* SkipList O(log n + k) esperado */
        SkipList* sl = skiplist_create();
        t0 = Clock::now();
        for (int i = 0; i < n; i++) skiplist_insert(sl, pool[i]);
        sum_b_sl += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) { int got = skiplist_range_query(sl, (Department)deptD(rng_), 3, 5, buf.data(), n); g_sink += got; }
        sum_qy_sl += ms_desde(t0);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) skiplist_remove(sl, pool[i]->department, pool[i]->priority, pool[i]->created_at, pool[i]->id);
        sum_rm_sl += ms_desde(t0);
        skiplist_destroy(sl);

        /* LinearIndex O(n) */
        LinearIndex* lin = linear_create(n > 8 ? n : 8);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) linear_insert(lin, pool[i]);
        sum_b_lin += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) { int got = linear_range_query(lin, (Department)deptD(rng_), 3, 5, buf.data(), n); g_sink += got; }
        sum_qy_lin += ms_desde(t0);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) linear_remove(lin, pool[i]->id);
        sum_rm_lin += ms_desde(t0);
        linear_destroy(lin);
    }

    double avg_b_avl=sum_b_avl/runs, avg_qy_avl=sum_qy_avl/runs, avg_rm_avl=sum_rm_avl/runs;
    double avg_b_sl =sum_b_sl /runs, avg_qy_sl =sum_qy_sl /runs, avg_rm_sl =sum_rm_sl /runs;
    double avg_b_lin=sum_b_lin/runs, avg_qy_lin=sum_qy_lin/runs, avg_rm_lin=sum_rm_lin/runs;
    double us_avl   = (q > 0) ? avg_qy_avl * 1000.0 / q : 0.0;
    double us_sl    = (q > 0) ? avg_qy_sl  * 1000.0 / q : 0.0;
    double us_lin   = (q > 0) ? avg_qy_lin * 1000.0 / q : 0.0;
    double g_avl_lin = (us_avl > 0) ? us_lin / us_avl : 0.0;
    double g_sl_lin  = (us_sl  > 0) ? us_lin / us_sl  : 0.0;
    double g_avl_sl  = (us_sl  > 0) ? us_avl / us_sl  : 0.0;

    std::printf("  RANGE (consulta por faixa prio 3-5 | %d rodadas)\n", runs);
    std::printf("    %-14s  insert=%7.3fms  remove=%7.3fms  query=%7.3fms  (%6.3fus/op)  mem=%6.1fKB\n",
                "avl_tree:",    avg_b_avl, avg_rm_avl, avg_qy_avl, us_avl, mem_avl);
    std::printf("    %-14s  insert=%7.3fms  remove=%7.3fms  query=%7.3fms  (%6.3fus/op)  mem=%6.1fKB\n",
                "skip_list:",   avg_b_sl,  avg_rm_sl,  avg_qy_sl,  us_sl,  mem_sl);
    std::printf("    %-14s  insert=%7.3fms  remove=%7.3fms  query=%7.3fms  (%6.3fus/op)  mem=%6.1fKB\n",
                "linear_index:",avg_b_lin, avg_rm_lin, avg_qy_lin, us_lin, mem_lin);
    std::printf("    >> avl %.2fx mais rapido que linear; skip %.2fx mais rapido que linear",
                g_avl_lin, g_sl_lin);
    if (g_avl_sl >= 1.0) std::printf("; avl %.2fx mais rapido que skip\n", g_avl_sl);
    else                  std::printf("; skip %.2fx mais rapido que avl\n", (us_avl > 0 ? us_sl / us_avl : 0.0));

    emite(out, "range", "avl_tree",     "avancada", n, q, avg_b_avl, avg_rm_avl, avg_qy_avl, mem_avl, 0.0);
    emite(out, "range", "skip_list",    "avancada", n, q, avg_b_sl,  avg_rm_sl,  avg_qy_sl,  mem_sl,  0.0);
    emite(out, "range", "linear_index", "ingenua",  n, q, avg_b_lin, avg_rm_lin, avg_qy_lin, mem_lin, 0.0);
}

/* ============================================================
 * CONNECTIVITY: union_find vs naive_components
 * Arestas aleatorias, consultas de conectividade.
 * ============================================================ */
void BenchmarkRunner::benchConnectivity(int n, int q, int runs,
                                        std::vector<BenchmarkRow>& out) {
    std::uniform_int_distribution<int> nodeD(0, n - 1);
    int numArestas = n / 2;
    double mem_uf  = (double)n * 8.0  / 1024.0;   /* parent[] + rank[]: 2*n*4B */
    double mem_nc  = (double)n * 32.0 / 1024.0;   /* lista adj: no(16B)+aresta(16B) */

    double sum_b_uf=0, sum_qy_uf=0;
    double sum_b_nc=0, sum_qy_nc=0;

    for (int r = 0; r < runs; r++) {
        /* Gera arestas e consultas frescas a cada rodada */
        std::vector<int> ea((size_t)numArestas), eb((size_t)numArestas);
        for (int i = 0; i < numArestas; i++) { ea[i] = nodeD(rng_); eb[i] = nodeD(rng_); }
        std::vector<int> qa((size_t)q), qb((size_t)q);
        for (int k = 0; k < q; k++) { qa[k] = nodeD(rng_); qb[k] = nodeD(rng_); }

        /* union_find: path compression + union by rank -> O(α(n)) ≈ O(1) */
        UnionFind* uf = uf_create(n);
        Clock::time_point t0 = Clock::now();
        for (int i = 0; i < numArestas; i++) uf_union(uf, ea[i], eb[i]);
        sum_b_uf += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) g_sink += uf_connected(uf, qa[k], qb[k]);
        sum_qy_uf += ms_desde(t0);
        uf_destroy(uf);

        /* naive_components: BFS a cada consulta -> O(n+m) por query */
        NaiveComponents* nc = nc_create(n);
        t0 = Clock::now();
        for (int i = 0; i < numArestas; i++) nc_add_edge(nc, ea[i], eb[i]);
        sum_b_nc += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) g_sink += nc_connected(nc, qa[k], qb[k]);
        sum_qy_nc += ms_desde(t0);
        nc_destroy(nc);
    }

    double avg_b_uf =sum_b_uf /runs, avg_qy_uf=sum_qy_uf/runs;
    double avg_b_nc =sum_b_nc /runs, avg_qy_nc=sum_qy_nc/runs;
    double us_uf    = (q > 0) ? avg_qy_uf * 1000.0 / q : 0.0;
    double us_nc    = (q > 0) ? avg_qy_nc * 1000.0 / q : 0.0;
    double ganho    = (us_uf > 0) ? us_nc / us_uf : 0.0;

    std::printf("  CONNECTIVITY (detectar conexao | %d rodadas)\n", runs);
    std::printf("    %-18s  insert=%7.3fms  query=%7.3fms  (%7.4fus/op)  mem=%6.1fKB\n",
                "union_find:",      avg_b_uf, avg_qy_uf, us_uf, mem_uf);
    std::printf("    %-18s  insert=%7.3fms  query=%7.3fms  (%7.4fus/op)  mem=%6.1fKB\n",
                "naive_components:", avg_b_nc, avg_qy_nc, us_nc, mem_nc);
    std::printf("    >> union_find %.1fx mais RAPIDO na consulta (BFS vs O(alfa(n)))\n", ganho);

    emite(out, "connectivity", "union_find",       "avancada", n, q, avg_b_uf, 0.0, avg_qy_uf, mem_uf, 0.0);
    emite(out, "connectivity", "naive_components", "ingenua",  n, q, avg_b_nc, 0.0, avg_qy_nc, mem_nc, 0.0);
}

/* ============================================================
 * NEAREST: kdtree vs bruteforce_nn
 * Vizinho mais proximo em espaco 2D (tempo_execucao x prioridade).
 * ============================================================ */
void BenchmarkRunner::benchNearest(int n, int q, int runs,
                                   std::vector<BenchmarkRow>& out,
                                   const std::vector<Task*>& pool) {
    std::uniform_real_distribution<double> xD(0.0, 600.0);
    std::uniform_real_distribution<double> yD(1.0, 5.0);
    double mem_kd = (double)n * 56.0 / 1024.0;   /* ~56 B/node */
    double mem_bf = (double)n * 24.0 / 1024.0;   /* ~24 B/entry */

    double sum_b_kd=0, sum_qy_kd=0;
    double sum_b_bf=0, sum_qy_bf=0;

    for (int r = 0; r < runs; r++) {
        std::vector<double> qx((size_t)q), qy_vec((size_t)q);
        for (int k = 0; k < q; k++) { qx[k] = xD(rng_); qy_vec[k] = yD(rng_); }

        /* KD-Tree O(sqrt n) esperado */
        KDTree* kd = kdtree_create();
        Clock::time_point t0 = Clock::now();
        for (int i = 0; i < n; i++) kdtree_insert(kd, pool[i]);
        sum_b_kd += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) { double d=0; Task* t = kdtree_nearest(kd, qx[k], qy_vec[k], &d); if (t) g_sink += (long)d; }
        sum_qy_kd += ms_desde(t0);
        kdtree_destroy(kd);

        /* Forca bruta O(n) */
        BruteForceNN* bf = bfnn_create(n > 8 ? n : 8);
        t0 = Clock::now();
        for (int i = 0; i < n; i++) bfnn_insert(bf, pool[i]);
        sum_b_bf += ms_desde(t0);
        t0 = Clock::now();
        for (int k = 0; k < q; k++) { double d=0; Task* t = bfnn_nearest(bf, qx[k], qy_vec[k], &d); if (t) g_sink += (long)d; }
        sum_qy_bf += ms_desde(t0);
        bfnn_destroy(bf);
    }

    double avg_b_kd =sum_b_kd /runs, avg_qy_kd=sum_qy_kd/runs;
    double avg_b_bf =sum_b_bf /runs, avg_qy_bf=sum_qy_bf/runs;
    double us_kd    = (q > 0) ? avg_qy_kd * 1000.0 / q : 0.0;
    double us_bf    = (q > 0) ? avg_qy_bf * 1000.0 / q : 0.0;
    double ganho    = (us_kd > 0) ? us_bf / us_kd : 0.0;

    std::printf("  NEAREST (vizinho mais proximo 2D | %d rodadas)\n", runs);
    std::printf("    %-14s  insert=%7.3fms  query=%7.3fms  (%6.3fus/op)  mem=%6.1fKB\n",
                "kdtree:",      avg_b_kd, avg_qy_kd, us_kd, mem_kd);
    std::printf("    %-14s  insert=%7.3fms  query=%7.3fms  (%6.3fus/op)  mem=%6.1fKB\n",
                "bruteforce_nn:", avg_b_bf, avg_qy_bf, us_bf, mem_bf);
    std::printf("    >> kdtree %.2fx mais RAPIDO na consulta que forca bruta\n", ganho);

    emite(out, "nearest", "kdtree",       "avancada", n, q, avg_b_kd, 0.0, avg_qy_kd, mem_kd, 0.0);
    emite(out, "nearest", "bruteforce_nn","ingenua",  n, q, avg_b_bf, 0.0, avg_qy_bf, mem_bf, 0.0);
}

/* ============================================================
 * run(): loop principal sobre tamanhos
 * ============================================================ */
std::vector<BenchmarkRow> BenchmarkRunner::run(const std::vector<int>& sizes,
                                               int queriesPerSize, int runs) {
    std::vector<BenchmarkRow> rows;
    for (int n : sizes) {
        if (n < 1) continue;
        std::printf("\n[n = %-6d | %d rodadas x %d consultas por par]\n",
                    n, runs, queriesPerSize);
        std::printf("%s\n", "---------------------------------------------------------------");
        std::vector<Task*> pool = makePool(n);

        benchLookup(n, queriesPerSize, runs, rows, pool);
        benchRange (n, queriesPerSize, runs, rows, pool);
        benchConnectivity(n, queriesPerSize, runs, rows);
        benchNearest(n, queriesPerSize, runs, rows, pool);

        for (Task* t : pool) task_destroy(t);
    }
    return rows;
}

bool BenchmarkRunner::writeCsv(const std::string& path,
                               const std::vector<BenchmarkRow>& rows) const {
    std::ofstream out(path);
    if (!out.is_open()) return false;
    out << "pair,structure,role,n,ops,insert_ms,remove_ms,query_ms,"
           "query_us_per_op,memory_kb,collision_rate\n";
    for (const auto& r : rows) {
        out << r.pair       << ',' << r.structure    << ',' << r.role << ','
            << r.n          << ',' << r.ops          << ','
            << r.insert_ms  << ',' << r.remove_ms    << ',' << r.query_ms  << ','
            << r.query_us_op << ',' << r.memory_kb   << ',' << r.collision_rate << '\n';
    }
    return true;
}
