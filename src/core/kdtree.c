#include "kdtree.h"
#include <stdlib.h>

typedef struct KDNode {
    Task*          task;
    double         x;   /* exec_time_sec */
    double         y;   /* priority */
    struct KDNode* left;
    struct KDNode* right;
} KDNode;

struct KDTree {
    KDNode* root;
    int     size;
};

KDTree* kdtree_create(void) {
    KDTree* t = (KDTree*)malloc(sizeof(KDTree));
    if (t == NULL) {
        return NULL;
    }
    t->root = NULL;
    t->size = 0;
    return t;
}

static void destroi_rec(KDNode* n) {
    if (n == NULL) {
        return;
    }
    destroi_rec(n->left);
    destroi_rec(n->right);
    free(n); /* nao libera a Task */
}

void kdtree_destroy(KDTree* t) {
    if (t == NULL) {
        return;
    }
    destroi_rec(t->root);
    free(t);
}

static double dist2(double ax, double ay, double bx, double by) {
    double dx = ax - bx;
    double dy = ay - by;
    return dx * dx + dy * dy; /* distancia euclidiana ao quadrado */
}

void kdtree_insert(KDTree* t, Task* task) {
    if (t == NULL || task == NULL) {
        return;
    }
    KDNode* novo = (KDNode*)malloc(sizeof(KDNode));
    if (novo == NULL) {
        return;
    }
    novo->task = task;
    novo->x = (double)task->exec_time_sec;
    novo->y = (double)task->priority;
    novo->left = NULL;
    novo->right = NULL;

    if (t->root == NULL) {
        t->root = novo;
        t->size++;
        return;
    }
    KDNode* atual = t->root;
    int eixo = 0; /* 0 = compara x, 1 = compara y; alterna por nivel */
    for (;;) {
        double coord_novo  = (eixo == 0) ? novo->x : novo->y;
        double coord_atual = (eixo == 0) ? atual->x : atual->y;
        if (coord_novo < coord_atual) {
            if (atual->left == NULL) {
                atual->left = novo;
                break;
            }
            atual = atual->left;
        } else {
            if (atual->right == NULL) {
                atual->right = novo;
                break;
            }
            atual = atual->right;
        }
        eixo = 1 - eixo;
    }
    t->size++;
}

/* ---- vizinho mais proximo (1-NN) com poda ---- */
static void nearest_rec(const KDNode* n, double x, double y, int eixo,
                        KDNode** melhor, double* melhor_d) {
    if (n == NULL) {
        return;
    }
    double d = dist2(x, y, n->x, n->y);
    if (d < *melhor_d) {
        *melhor_d = d;
        *melhor = (KDNode*)n;
    }
    double coord_q = (eixo == 0) ? x : y;
    double coord_n = (eixo == 0) ? n->x : n->y;
    double diff = coord_q - coord_n;

    const KDNode* perto = (diff < 0) ? n->left : n->right;
    const KDNode* longe = (diff < 0) ? n->right : n->left;

    nearest_rec(perto, x, y, 1 - eixo, melhor, melhor_d);
    /* So vale a pena explorar o outro lado se o plano de corte estiver
     * mais perto que o melhor atual (poda). */
    if (diff * diff < *melhor_d) {
        nearest_rec(longe, x, y, 1 - eixo, melhor, melhor_d);
    }
}

Task* kdtree_nearest(const KDTree* t, double x, double y, double* out_dist) {
    if (t == NULL || t->root == NULL) {
        return NULL;
    }
    KDNode* melhor = NULL;
    double melhor_d = 1e300;
    nearest_rec(t->root, x, y, 0, &melhor, &melhor_d);
    if (out_dist != NULL) {
        *out_dist = melhor_d;
    }
    return melhor ? melhor->task : NULL;
}

/* ---- k vizinhos mais proximos ---- */
/* Mantemos um vetor ordenado de tamanho <= k com os melhores ate agora.
 * Para k pequeno (uso tipico: deteccao de outlier) isso e simples e
 * eficiente o bastante. */
typedef struct {
    Task**  tasks;
    double* dists;
    int     k;
    int     count;
} KHeap;

static void kheap_offer(KHeap* kh, Task* task, double d) {
    /* Rejeita se a lista esta cheia e a distancia nao melhora o pior candidato. */
    if (kh->count == kh->k && d >= kh->dists[kh->count - 1]) {
        return;
    }
    /* Insertion sort: desloca para a direita ate achar a posicao certa.
     * Se a lista ainda nao encheu, expande (count++).
     * Se ja esta cheia, o ultimo elemento e descartado pelo deslocamento. */
    int fim = (kh->count < kh->k) ? kh->count : kh->count - 1;
    int i = fim - 1;
    while (i >= 0 && kh->dists[i] > d) {
        kh->dists[i + 1] = kh->dists[i];
        kh->tasks[i + 1] = kh->tasks[i];
        i--;
    }
    kh->dists[i + 1] = d;
    kh->tasks[i + 1] = task;
    if (kh->count < kh->k) kh->count++;
}

/* Maior distancia atualmente na lista (limite para poda). */
static double kheap_pior(const KHeap* kh) {
    if (kh->count < kh->k) {
        return 1e300; /* ainda nao encheu: aceita qualquer coisa */
    }
    return kh->dists[kh->count - 1];
}

static void knn_rec(const KDNode* n, double x, double y, int eixo, KHeap* kh) {
    if (n == NULL) {
        return;
    }
    double d = dist2(x, y, n->x, n->y);
    kheap_offer(kh, n->task, d);

    double coord_q = (eixo == 0) ? x : y;
    double coord_n = (eixo == 0) ? n->x : n->y;
    double diff = coord_q - coord_n;

    const KDNode* perto = (diff < 0) ? n->left : n->right;
    const KDNode* longe = (diff < 0) ? n->right : n->left;

    knn_rec(perto, x, y, 1 - eixo, kh);
    if (diff * diff < kheap_pior(kh)) {
        knn_rec(longe, x, y, 1 - eixo, kh);
    }
}

int kdtree_k_nearest(const KDTree* t, double x, double y, int k,
                     Task** out, double* out_dists) {
    if (t == NULL || t->root == NULL || out == NULL || k <= 0) {
        return 0;
    }
    KHeap kh;
    kh.tasks = (Task**)malloc(sizeof(Task*) * (size_t)k);
    kh.dists = (double*)malloc(sizeof(double) * (size_t)k);
    if (kh.tasks == NULL || kh.dists == NULL) {
        free(kh.tasks);
        free(kh.dists);
        return 0;
    }
    kh.k = k;
    kh.count = 0;

    knn_rec(t->root, x, y, 0, &kh);

    for (int i = 0; i < kh.count; i++) {
        out[i] = kh.tasks[i];
        if (out_dists != NULL) {
            out_dists[i] = kh.dists[i];
        }
    }
    int total = kh.count;
    free(kh.tasks);
    free(kh.dists);
    return total;
}

int kdtree_size(const KDTree* t) {
    return t ? t->size : 0;
}
