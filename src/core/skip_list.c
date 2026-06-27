#include "skip_list.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/* ---- constantes ---- */
#define SL_MAX_LEVEL 16   /* suporta ate ~2^16 elementos com p=0.5 */

/* ---- no interno ---- */
typedef struct SLNode {
    Department     dept;
    int            priority;
    double         created_at;
    int            id;
    Task*          task;
    int            level;      /* numero de forward pointers deste no */
    struct SLNode* fwd[];      /* C99 flexible array: fwd[0..level-1] */
} SLNode;

struct SkipList {
    SLNode*      head;         /* sentinela com SL_MAX_LEVEL ponteiros */
    int          level;        /* nivel maximo em uso (1-indexed) */
    int          size;
    unsigned int rng_state;    /* LCG para geracao de niveis */
};

/* ---- comparacao de chave composta (< 0, 0, > 0) ---- */
static int keycmp(Department d1, int p1, double t1, int id1,
                  Department d2, int p2, double t2, int id2) {
    if (d1 != d2) return (d1 < d2) ? -1 : 1;
    if (p1 != p2) return (p1 < p2) ? -1 : 1;
    if (t1 < t2)  return -1;
    if (t1 > t2)  return  1;
    return (id1 < id2) ? -1 : (id1 > id2) ? 1 : 0;
}

/* ---- LCG: promove enquanto bit 15 == 1 (~50% por nivel) ---- */
static int randomLevel(SkipList* sl) {
    int level = 1;
    while (level < SL_MAX_LEVEL) {
        sl->rng_state = sl->rng_state * 1664525u + 1013904223u;
        if ((sl->rng_state & 0x8000u) == 0) break;
        level++;
    }
    return level;
}

/* ---- aloca um no com 'level' forward pointers ---- */
static SLNode* makeNode(int level, Department dept, int prio,
                        double created_at, int id, Task* task) {
    SLNode* n = malloc(sizeof(SLNode) + (size_t)level * sizeof(SLNode*));
    if (!n) return NULL;
    n->dept       = dept;
    n->priority   = prio;
    n->created_at = created_at;
    n->id         = id;
    n->task       = task;
    n->level      = level;
    memset(n->fwd, 0, (size_t)level * sizeof(SLNode*));
    return n;
}

/* ================================================================ */

SkipList* skiplist_create(void) {
    SkipList* sl = malloc(sizeof(SkipList));
    if (!sl) return NULL;
    /* sentinela: key irrelevante, nunca comparado diretamente */
    sl->head = makeNode(SL_MAX_LEVEL, (Department)0, INT_MIN, -1e300, INT_MIN, NULL);
    if (!sl->head) { free(sl); return NULL; }
    sl->level     = 1;
    sl->size      = 0;
    sl->rng_state = 0xdeadbeef;
    return sl;
}

void skiplist_destroy(SkipList* sl) {
    if (!sl) return;
    SLNode* cur = sl->head;
    while (cur) {
        SLNode* nxt = cur->fwd[0];
        free(cur);
        cur = nxt;
    }
    free(sl);
}

int skiplist_size(const SkipList* sl)   { return sl ? sl->size  : 0; }
int skiplist_levels(const SkipList* sl) { return sl ? sl->level : 0; }

/* ---- insercao ---- */
void skiplist_insert(SkipList* sl, Task* task) {
    SLNode* update[SL_MAX_LEVEL];
    SLNode* cur = sl->head;

    /* descida nivel a nivel: cur avanca enquanto fwd[i] < nova chave */
    for (int i = sl->level - 1; i >= 0; i--) {
        while (cur->fwd[i] != NULL &&
               keycmp(cur->fwd[i]->dept, cur->fwd[i]->priority,
                      cur->fwd[i]->created_at, cur->fwd[i]->id,
                      task->department, task->priority,
                      task->created_at, task->id) < 0) {
            cur = cur->fwd[i];
        }
        update[i] = cur;
    }

    int lv = randomLevel(sl);
    if (lv > sl->level) {
        for (int i = sl->level; i < lv; i++) update[i] = sl->head;
        sl->level = lv;
    }

    SLNode* n = makeNode(lv, task->department, task->priority,
                         task->created_at, task->id, task);
    if (!n) return;

    for (int i = 0; i < lv; i++) {
        n->fwd[i]       = update[i]->fwd[i];
        update[i]->fwd[i] = n;
    }
    sl->size++;
}

/* ---- remocao ---- */
int skiplist_remove(SkipList* sl, Department dept, int priority,
                    double created_at, int id) {
    SLNode* update[SL_MAX_LEVEL];
    SLNode* cur = sl->head;

    for (int i = sl->level - 1; i >= 0; i--) {
        while (cur->fwd[i] != NULL &&
               keycmp(cur->fwd[i]->dept, cur->fwd[i]->priority,
                      cur->fwd[i]->created_at, cur->fwd[i]->id,
                      dept, priority, created_at, id) < 0) {
            cur = cur->fwd[i];
        }
        update[i] = cur;
    }

    SLNode* target = cur->fwd[0];
    if (!target || keycmp(target->dept, target->priority,
                          target->created_at, target->id,
                          dept, priority, created_at, id) != 0) {
        return 0; /* nao encontrado */
    }

    for (int i = 0; i < sl->level; i++) {
        if (update[i]->fwd[i] != target) break;
        update[i]->fwd[i] = target->fwd[i];
    }
    /* reduz o nivel se os niveis superiores ficaram vazios */
    while (sl->level > 1 && sl->head->fwd[sl->level - 1] == NULL)
        sl->level--;

    free(target);
    sl->size--;
    return 1;
}

/* ---- range query ---- */
int skiplist_range_query(const SkipList* sl, Department dept,
                         int pmin, int pmax, Task** out, int max_out) {
    if (!sl || !out || max_out <= 0) return 0;

    /* Posiciona cur logo antes do primeiro no com (dept, pmin, ...).
     * Avanca enquanto: fwd[i]->dept < dept
     *              OU  fwd[i]->dept == dept AND fwd[i]->priority < pmin   */
    SLNode* cur = sl->head;
    for (int i = sl->level - 1; i >= 0; i--) {
        while (cur->fwd[i] != NULL) {
            SLNode* nxt = cur->fwd[i];
            if (nxt->dept < dept ||
                (nxt->dept == dept && nxt->priority < pmin)) {
                cur = nxt;
            } else {
                break;
            }
        }
    }

    /* Itera no nivel 0: todos os nos com dept == dept e pmin <= prio <= pmax */
    int count = 0;
    SLNode* it = cur->fwd[0];
    while (it != NULL && count < max_out) {
        if (it->dept != dept || it->priority > pmax) break;
        out[count++] = it->task;
        it = it->fwd[0];
    }
    return count;
}
