/* =============================================================
 *  core_demo.c - smoke test do nucleo C (src/core/).
 *
 *  Bateria de verificacoes diretas que confirma o comportamento
 *  essencial de cada uma das 10 estruturas e a consistencia entre
 *  cada estrutura "avancada" e seu baseline ingenuo (Secao 6).
 *
 *  Compilar (a partir da raiz do projeto):
 *    gcc -std=c11 -Wall -Wextra -O2 \
 *      src/core/common.c src/core/task.c src/core/employee.c \
 *      src/core/heap.c src/core/hash_table.c src/core/cuckoo_hash.c \
 *      src/core/avl_tree.c src/core/skip_list.c src/core/linear_index.c \
 *      src/core/union_find.c src/core/naive_components.c \
 *      src/core/kdtree.c src/core/bruteforce_nn.c \
 *      tests/core_demo.c -o tests/core_demo -lm
 * ============================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "../src/core/common.h"
#include "../src/core/task.h"
#include "../src/core/employee.h"
#include "../src/core/heap.h"
#include "../src/core/hash_table.h"
#include "../src/core/cuckoo_hash.h"
#include "../src/core/avl_tree.h"
#include "../src/core/skip_list.h"
#include "../src/core/linear_index.h"
#include "../src/core/union_find.h"
#include "../src/core/naive_components.h"
#include "../src/core/kdtree.h"
#include "../src/core/bruteforce_nn.h"

static int g_total = 0;
static int g_pass = 0;

/* Macro de verificacao: registra um check, imprime OK/FALHOU. */
#define CHECK(cond, msg) do {                                  \
    g_total++;                                                 \
    if (cond) { g_pass++; printf("  [OK]    %s\n", (msg)); }    \
    else      {           printf("  [FALHOU] %s\n", (msg)); }   \
} while (0)

/* Banco de tarefas criadas pelo teste (o teste e dono da memoria,
 * ja que as estruturas do nucleo nunca sao donas - ver Secao 12). */
#define MAX_TASKS 5000
static Task* g_tasks[MAX_TASKS];
static int   g_ntasks = 0;

static Task* nova_task(int id, Department dept, int prio, int exec, double t) {
    Task* tk = task_create(id, dept, prio, exec, t);
    g_tasks[g_ntasks++] = tk;
    return tk;
}

static void libera_tudo(void) {
    for (int i = 0; i < g_ntasks; i++) {
        task_destroy(g_tasks[i]);
    }
    g_ntasks = 0;
}

/* ---------------------------------------------------------------- */
static void teste_common_task_employee(void) {
    printf("\n-- common / task / employee --\n");
    CHECK(department_from_name("cozinha") == DEPT_COZINHA,
          "department_from_name reconhece 'cozinha'");
    CHECK(department_from_name("inexistente") == DEPT_COUNT,
          "department_from_name rejeita nome invalido");

    Task* t = nova_task(0, DEPT_LIMPEZA, 3, 120, 10.0);
    CHECK(t != NULL && t->employee_id == -1 && t->parent_id == -1,
          "task_create inicia nao-designada e como raiz");

    Employee* e = employee_create(7, DEPT_COZINHA);
    CHECK(e != NULL && e->busy == 0 && e->current_task_id == -1,
          "employee_create inicia livre");
    employee_destroy(e);
}

/* ---------------------------------------------------------------- */
static void teste_heap(void) {
    printf("\n-- heap (fila de prioridade) --\n");
    Heap* h = heap_create(4);

    /* prioridades variadas */
    Task* a = nova_task(100, DEPT_LIMPEZA, 2, 60, 1.0);
    Task* b = nova_task(101, DEPT_LIMPEZA, 5, 60, 2.0);
    Task* c = nova_task(102, DEPT_LIMPEZA, 3, 60, 3.0);
    heap_push(h, a);
    heap_push(h, b);
    heap_push(h, c);
    CHECK(heap_peek(h) == b, "heap_peek retorna a maior prioridade");
    CHECK(heap_size(h) == 3, "heap_size correto apos 3 pushes");

    /* desempate por created_at: duas de prioridade 4, a que chegou
     * antes (created_at menor) deve sair primeiro */
    Heap* h2 = heap_create(2);
    Task* d1 = nova_task(110, DEPT_COZINHA, 4, 30, 50.0); /* chegou depois */
    Task* d2 = nova_task(111, DEPT_COZINHA, 4, 30, 20.0); /* chegou antes  */
    heap_push(h2, d1);
    heap_push(h2, d2);
    CHECK(heap_pop(h2) == d2,
          "heap desempata por created_at (FIFO em prioridade igual)");

    /* ordem total de saida: b(5) > c(3) > a(2) */
    Task* p1 = heap_pop(h);
    Task* p2 = heap_pop(h);
    Task* p3 = heap_pop(h);
    CHECK(p1 == b && p2 == c && p3 == a, "heap_pop devolve em ordem decrescente");
    CHECK(heap_pop(h) == NULL && heap_is_empty(h), "heap vazio devolve NULL");

    /* baseline ingenuo concorda com o heap */
    Task* arr[3] = { a, b, c };
    int idx = heap_naive_find_max_index(arr, 3);
    CHECK(idx == 1 /* b */, "baseline linear acha o mesmo maximo do heap");

    heap_destroy(h);
    heap_destroy(h2);
}

/* ---------------------------------------------------------------- */
static void teste_hash_cuckoo(void) {
    printf("\n-- hash table + cuckoo (lookup por id) --\n");

    /* poucos buckets de proposito para forcar colisoes */
    HashTable* ht = hash_table_create(8);
    CuckooHash* ck = cuckoo_create(4);

    const int N = 200;
    Task* refs[200];
    for (int i = 0; i < N; i++) {
        Task* t = nova_task(1000 + i, (Department)(i % DEPT_COUNT),
                            (i % 5) + 1, 30 + i, (double)i);
        refs[i] = t;
        hash_table_put(ht, t->id, t);
        cuckoo_put(ck, t->id, t);
    }

    CHECK(hash_table_size(ht) == N, "hash_table_size correto");
    CHECK(cuckoo_size(ck) == N, "cuckoo_size correto");
    CHECK(hash_table_get(ht, 1000 + 137) == refs[137], "hash_table_get acha a task");
    CHECK(cuckoo_get(ck, 1000 + 137) == refs[137], "cuckoo_get acha a task");
    CHECK(hash_table_get(ht, 999999) == NULL, "hash_table_get devolve NULL p/ ausente");
    CHECK(cuckoo_get(ck, 999999) == NULL, "cuckoo_get devolve NULL p/ ausente");

    /* as duas estruturas concordam em todos os lookups */
    int concordam = 1;
    for (int i = 0; i < N; i++) {
        if (hash_table_get(ht, 1000 + i) != cuckoo_get(ck, 1000 + i)) {
            concordam = 0;
            break;
        }
    }
    CHECK(concordam, "hash e cuckoo concordam em todos os lookups");

    CHECK(hash_table_collisions(ht) > 0,
          "hash table registrou colisoes (metrica de chaining)");
    CHECK(cuckoo_rehashes(ck) > 0,
          "cuckoo precisou rehash ao crescer (metrica)");

    /* remocao */
    CHECK(hash_table_remove(ht, 1000 + 50) == 1 &&
          hash_table_get(ht, 1000 + 50) == NULL,
          "hash_table_remove remove de fato");
    CHECK(cuckoo_remove(ck, 1000 + 50) == 1 &&
          cuckoo_get(ck, 1000 + 50) == NULL,
          "cuckoo_remove remove de fato");

    hash_table_destroy(ht);
    cuckoo_destroy(ck);
}

/* ---------------------------------------------------------------- */
static void teste_avl_linear(void) {
    printf("\n-- avl + indice linear (range query) --\n");

    AVLTree* avl = avl_create();
    LinearIndex* lin = linear_create(16);

    const int N = 1000;
    for (int i = 0; i < N; i++) {
        Task* t = nova_task(2000 + i, (Department)(i % DEPT_COUNT),
                            (i % 5) + 1, 30 + (i % 300), (double)i);
        avl_insert(avl, t);
        linear_insert(lin, t);
    }

    CHECK(avl_size(avl) == N, "avl_size correto");
    CHECK(linear_size(lin) == N, "linear_size correto");

    /* altura deve ser logaritmica (AVL), nao degenerada */
    double limite = 2.0 * (log((double)N) / log(2.0)) + 2.0;
    CHECK((double)avl_height(avl) <= limite,
          "altura da AVL e O(log n) (balanceada)");

    /* range query: depto LIMPEZA, prioridade 3..5 */
    Task* outA[1000];
    Task* outL[1000];
    int nA = avl_range_query(avl, DEPT_LIMPEZA, 3, 5, outA, 1000);
    int nL = linear_range_query(lin, DEPT_LIMPEZA, 3, 5, outL, 1000);
    CHECK(nA == nL && nA > 0,
          "avl e indice linear retornam o mesmo tamanho de range");

    /* todos os resultados da AVL respeitam o filtro */
    int validos = 1;
    for (int i = 0; i < nA; i++) {
        if (outA[i]->department != DEPT_LIMPEZA ||
            outA[i]->priority < 3 || outA[i]->priority > 5) {
            validos = 0;
            break;
        }
    }
    CHECK(validos, "todo resultado do range da AVL respeita o filtro");

    /* remocao na AVL */
    Task* alvo = g_tasks[g_ntasks - N]; /* a primeira task inserida no laco */
    int ok = avl_remove(avl, alvo->department, alvo->priority,
                        alvo->created_at, alvo->id);
    CHECK(ok == 1 && avl_size(avl) == N - 1, "avl_remove remove e ajusta size");

    avl_destroy(avl);
    linear_destroy(lin);
}

/* ---------------------------------------------------------------- */
static void teste_skip_list(void) {
    printf("\n-- skip list (range query alternativa a AVL) --\n");

    SkipList* sl  = skiplist_create();
    AVLTree*  avl = avl_create();

    const int N = 1000;
    for (int i = 0; i < N; i++) {
        Task* t = nova_task(5000 + i, (Department)(i % DEPT_COUNT),
                            (i % 5) + 1, 30 + (i % 300), (double)i);
        skiplist_insert(sl, t);
        avl_insert(avl, t);
    }

    CHECK(skiplist_size(sl) == N, "skiplist_size correto apos N insercoes");
    CHECK(skiplist_levels(sl) > 1, "skip list usou mais de 1 nivel (probabilistico)");

    /* range query: depto MANUTENCAO, prioridade 2..4 */
    Task* outSL[1000];
    Task* outAVL[1000];
    int nSL  = skiplist_range_query(sl,  DEPT_MANUTENCAO, 2, 4, outSL,  1000);
    int nAVL = avl_range_query(avl, DEPT_MANUTENCAO, 2, 4, outAVL, 1000);
    CHECK(nSL > 0 && nSL == nAVL,
          "skip list e AVL retornam o mesmo numero de resultados no range");

    /* todos os resultados respeitam o filtro */
    int validos = 1;
    for (int i = 0; i < nSL; i++) {
        if (outSL[i]->department != DEPT_MANUTENCAO ||
            outSL[i]->priority < 2 || outSL[i]->priority > 4) {
            validos = 0;
            break;
        }
    }
    CHECK(validos, "todo resultado do range da skip list respeita o filtro");

    /* os conjuntos de resultados sao identicos (mesma ordem: depto/prio/ts/id) */
    int concordam = (nSL == nAVL);
    for (int i = 0; i < nSL && concordam; i++) {
        if (outSL[i]->id != outAVL[i]->id) concordam = 0;
    }
    CHECK(concordam, "skip list e AVL concordam em todos os resultados (mesma ordem)");

    /* remocao: remove a primeira tarefa inserida e verifica tamanho */
    Task* alvo = g_tasks[g_ntasks - N];
    int ok = skiplist_remove(sl, alvo->department, alvo->priority,
                             alvo->created_at, alvo->id);
    CHECK(ok == 1 && skiplist_size(sl) == N - 1,
          "skiplist_remove remove de fato e ajusta size");

    /* range query apos remocao nao inclui a tarefa removida */
    int nSL2 = skiplist_range_query(sl, alvo->department,
                                    alvo->priority, alvo->priority,
                                    outSL, 1000);
    int removida_ausente = 1;
    for (int i = 0; i < nSL2; i++) {
        if (outSL[i]->id == alvo->id) { removida_ausente = 0; break; }
    }
    CHECK(removida_ausente, "tarefa removida nao aparece no range seguinte");

    skiplist_destroy(sl);
    avl_destroy(avl);
}

/* ---------------------------------------------------------------- */
static void teste_union_find(void) {
    printf("\n-- union-find + componentes ingenuos --\n");

    const int N = 50;
    UnionFind* uf = uf_create(N);
    NaiveComponents* nc = nc_create(N);

    /* cria 'correntes': 0-1-2, 10-11, 20-21-22-23 */
    int pares[][2] = { {0,1},{1,2}, {10,11}, {20,21},{21,22},{22,23} };
    int np = (int)(sizeof(pares) / sizeof(pares[0]));
    for (int i = 0; i < np; i++) {
        uf_union(uf, pares[i][0], pares[i][1]);
        nc_add_edge(nc, pares[i][0], pares[i][1]);
    }

    CHECK(uf_connected(uf, 0, 2) == 1, "union-find: 0 e 2 conectados");
    CHECK(uf_connected(uf, 0, 10) == 0, "union-find: 0 e 10 NAO conectados");
    CHECK(uf_connected(uf, 20, 23) == 1, "union-find: 20 e 23 conectados");

    /* baseline ingenuo concorda */
    CHECK(nc_connected(nc, 0, 2) == uf_connected(uf, 0, 2) &&
          nc_connected(nc, 0, 10) == uf_connected(uf, 0, 10) &&
          nc_connected(nc, 20, 23) == uf_connected(uf, 20, 23),
          "BFS ingenua concorda com union-find na conectividade");

    /* contagem de componentes: N nos, 3 grupos formados de 2+2+3=7 nos
     * (reduzindo 4 unioes efetivas dos 6 pares -> mas conta via count) */
    CHECK(uf_count(uf) == nc_count(nc),
          "union-find e BFS ingenua concordam no numero de componentes");

    uf_destroy(uf);
    nc_destroy(nc);
}

/* ---------------------------------------------------------------- */
static void teste_kdtree_bruteforce(void) {
    printf("\n-- kd-tree + forca bruta (vizinho mais proximo) --\n");

    KDTree* kd = kdtree_create();
    BruteForceNN* bf = bfnn_create(16);

    const int N = 500;
    for (int i = 0; i < N; i++) {
        int exec = 10 + (i * 37) % 600;   /* espalha no eixo x */
        int prio = (i % 5) + 1;           /* eixo y: 1..5 */
        Task* t = nova_task(3000 + i, (Department)(i % DEPT_COUNT),
                            prio, exec, (double)i);
        kdtree_insert(kd, t);
        bfnn_insert(bf, t);
    }
    CHECK(kdtree_size(kd) == N, "kdtree_size correto");
    CHECK(bfnn_size(bf) == N, "bfnn_size correto");

    /* a KD-Tree e a forca bruta devem achar a MESMA distancia minima
     * para varias consultas */
    int concordam = 1;
    double consultas[][2] = { {100, 3}, {0, 1}, {599, 5}, {321, 2}, {45, 4} };
    int nq = (int)(sizeof(consultas) / sizeof(consultas[0]));
    for (int q = 0; q < nq; q++) {
        double dk = 0, db = 0;
        kdtree_nearest(kd, consultas[q][0], consultas[q][1], &dk);
        bfnn_nearest(bf, consultas[q][0], consultas[q][1], &db);
        if (fabs(dk - db) > 1e-9) {
            concordam = 0;
            break;
        }
    }
    CHECK(concordam, "kd-tree e forca bruta acham a mesma distancia minima");

    /* k vizinhos mais proximos: devolve k em ordem crescente de distancia */
    Task* outk[10];
    double distk[10];
    int got = kdtree_k_nearest(kd, 200.0, 3.0, 5, outk, distk);
    CHECK(got == 5, "kdtree_k_nearest devolve k vizinhos");
    int ordenado = 1;
    for (int i = 1; i < got; i++) {
        if (distk[i] < distk[i - 1]) {
            ordenado = 0;
            break;
        }
    }
    CHECK(ordenado, "k vizinhos vem em ordem crescente de distancia");

    /* o 1o vizinho do k-NN coincide com o nearest simples */
    double d1 = 0;
    Task* nn = kdtree_nearest(kd, 200.0, 3.0, &d1);
    CHECK(got > 0 && outk[0] == nn,
          "o 1o do k-NN coincide com o vizinho mais proximo");

    kdtree_destroy(kd);
    bfnn_destroy(bf);
}

int main(void) {
    printf("================================================\n");
    printf("  Smoke test do nucleo C - Gestao Hoteleira\n");
    printf("================================================\n");

    teste_common_task_employee();
    teste_heap();
    teste_hash_cuckoo();
    teste_avl_linear();
    teste_skip_list();
    teste_union_find();
    teste_kdtree_bruteforce();

    libera_tudo();

    printf("\n================================================\n");
    printf("=== Resultado: %d/%d checks passaram ===\n", g_pass, g_total);
    printf("================================================\n");

    return (g_pass == g_total) ? 0 : 1;
}
