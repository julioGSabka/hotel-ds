#include "avl_tree.h"
#include <stdlib.h>

typedef struct AVLNode {
    Task*           task;
    struct AVLNode* left;
    struct AVLNode* right;
    int             height;
} AVLNode;

struct AVLTree {
    AVLNode* root;
    int      size;
};

/* ---- comparacao da chave composta (dept, priority, created_at, id) ----
 * Retorna <0, 0 ou >0 (estilo strcmp). O id no final garante que duas
 * tarefas distintas nunca tenham chave igual. */
static int cmp_chave(Department da, int pa, double ca, int ia,
                     Department db, int pb, double cb, int ib) {
    if (da != db) return (da < db) ? -1 : 1;
    if (pa != pb) return (pa < pb) ? -1 : 1;
    if (ca != cb) return (ca < cb) ? -1 : 1;
    if (ia != ib) return (ia < ib) ? -1 : 1;
    return 0;
}

static int cmp_task(const Task* a, const Task* b) {
    return cmp_chave(a->department, a->priority, a->created_at, a->id,
                     b->department, b->priority, b->created_at, b->id);
}

static int altura(const AVLNode* n) {
    return n ? n->height : 0;
}

static int max_int(int a, int b) {
    return a > b ? a : b;
}

static void atualiza_altura(AVLNode* n) {
    n->height = 1 + max_int(altura(n->left), altura(n->right));
}

static int fator_balanceamento(const AVLNode* n) {
    return n ? altura(n->left) - altura(n->right) : 0;
}

static AVLNode* novo_no(Task* task) {
    AVLNode* n = (AVLNode*)malloc(sizeof(AVLNode));
    if (n == NULL) {
        return NULL;
    }
    n->task = task;
    n->left = NULL;
    n->right = NULL;
    n->height = 1;
    return n;
}

static AVLNode* rotaciona_direita(AVLNode* y) {
    AVLNode* x = y->left;
    AVLNode* t2 = x->right;
    x->right = y;
    y->left = t2;
    atualiza_altura(y);
    atualiza_altura(x);
    return x;
}

static AVLNode* rotaciona_esquerda(AVLNode* x) {
    AVLNode* y = x->right;
    AVLNode* t2 = y->left;
    y->left = x;
    x->right = t2;
    atualiza_altura(x);
    atualiza_altura(y);
    return y;
}

/* Rebalanceia o no apos insercao/remocao. */
static AVLNode* rebalanceia(AVLNode* n) {
    atualiza_altura(n);
    int fb = fator_balanceamento(n);
    if (fb > 1) { /* pesado a esquerda */
        if (fator_balanceamento(n->left) < 0) {
            n->left = rotaciona_esquerda(n->left); /* caso esquerda-direita */
        }
        return rotaciona_direita(n);
    }
    if (fb < -1) { /* pesado a direita */
        if (fator_balanceamento(n->right) > 0) {
            n->right = rotaciona_direita(n->right); /* caso direita-esquerda */
        }
        return rotaciona_esquerda(n);
    }
    return n;
}

AVLTree* avl_create(void) {
    AVLTree* t = (AVLTree*)malloc(sizeof(AVLTree));
    if (t == NULL) {
        return NULL;
    }
    t->root = NULL;
    t->size = 0;
    return t;
}

static void destroi_rec(AVLNode* n) {
    if (n == NULL) {
        return;
    }
    destroi_rec(n->left);
    destroi_rec(n->right);
    free(n); /* nao libera a Task */
}

void avl_destroy(AVLTree* t) {
    if (t == NULL) {
        return;
    }
    destroi_rec(t->root);
    free(t);
}

static AVLNode* insere_rec(AVLNode* n, Task* task, int* inseriu) {
    if (n == NULL) {
        *inseriu = 1;
        return novo_no(task);
    }
    int c = cmp_task(task, n->task);
    if (c < 0) {
        n->left = insere_rec(n->left, task, inseriu);
    } else if (c > 0) {
        n->right = insere_rec(n->right, task, inseriu);
    } else {
        /* chave ja existe (mesmo id): nao duplica */
        *inseriu = 0;
        return n;
    }
    return rebalanceia(n);
}

void avl_insert(AVLTree* t, Task* task) {
    if (t == NULL || task == NULL) {
        return;
    }
    int inseriu = 0;
    t->root = insere_rec(t->root, task, &inseriu);
    if (inseriu) {
        t->size++;
    }
}

static AVLNode* min_no(AVLNode* n) {
    while (n->left != NULL) {
        n = n->left;
    }
    return n;
}

static AVLNode* remove_rec(AVLNode* n,
                           Department dept, int priority, double created_at,
                           int id, int* removeu) {
    if (n == NULL) {
        return NULL;
    }
    int c = cmp_chave(dept, priority, created_at, id,
                      n->task->department, n->task->priority,
                      n->task->created_at, n->task->id);
    if (c < 0) {
        n->left = remove_rec(n->left, dept, priority, created_at, id, removeu);
    } else if (c > 0) {
        n->right = remove_rec(n->right, dept, priority, created_at, id, removeu);
    } else {
        *removeu = 1;
        if (n->left == NULL || n->right == NULL) {
            AVLNode* filho = n->left ? n->left : n->right;
            free(n);
            return filho;
        }
        /* dois filhos: substitui pelo sucessor (menor da subarvore direita) */
        AVLNode* suc = min_no(n->right);
        n->task = suc->task;
        n->right = remove_rec(n->right, suc->task->department,
                              suc->task->priority, suc->task->created_at,
                              suc->task->id, removeu);
    }
    return rebalanceia(n);
}

int avl_remove(AVLTree* t, Department dept, int priority,
               double created_at, int id) {
    if (t == NULL) {
        return 0;
    }
    int removeu = 0;
    t->root = remove_rec(t->root, dept, priority, created_at, id, &removeu);
    if (removeu) {
        t->size--;
    }
    return removeu;
}

int avl_height(const AVLTree* t) {
    return t ? altura(t->root) : 0;
}

int avl_size(const AVLTree* t) {
    return t ? t->size : 0;
}

/* Percurso in-order podado pela chave composta (dept, priority, ...).
 * Tres casos mutuamente exclusivos, sem valores sentinela:
 *   1. No esta ANTES do intervalo  -> so a subarvore direita pode ter resultados.
 *   2. No esta APOS o intervalo    -> so a subarvore esquerda pode ter resultados.
 *   3. No esta DENTRO do intervalo -> visita e desce dos dois lados.
 * A ordem dentro do mesmo (dept, priority) nao importa para poda: como
 * created_at e id variam livremente, todos os nos com a mesma prioridade
 * podem estar em qualquer lado da arvore. */
static void range_rec(const AVLNode* n, Department dept, int pmin, int pmax,
                      Task** out, int max_out, int* count) {
    if (n == NULL || *count >= max_out) {
        return;
    }
    const Task* tk = n->task;
    int d = (int)tk->department;
    int q = (int)dept;

    /* Caso 1: no antes do intervalo (depto menor, ou mesmo depto + prio abaixo). */
    if (d < q || (d == q && tk->priority < pmin)) {
        range_rec(n->right, dept, pmin, pmax, out, max_out, count);
        return;
    }
    /* Caso 2: no apos o intervalo (depto maior, ou mesmo depto + prio acima). */
    if (d > q || (d == q && tk->priority > pmax)) {
        range_rec(n->left, dept, pmin, pmax, out, max_out, count);
        return;
    }
    /* Caso 3: dentro do intervalo — in-order: esquerda, visita, direita. */
    range_rec(n->left, dept, pmin, pmax, out, max_out, count);
    if (*count < max_out) {
        out[*count] = n->task;
        (*count)++;
    }
    range_rec(n->right, dept, pmin, pmax, out, max_out, count);
}

int avl_range_query(const AVLTree* t, Department dept, int pmin, int pmax,
                    Task** out, int max_out) {
    if (t == NULL || out == NULL || max_out <= 0) {
        return 0;
    }
    int count = 0;
    range_rec(t->root, dept, pmin, pmax, out, max_out, &count);
    return count;
}
