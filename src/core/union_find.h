#ifndef HOTEL_UNION_FIND_H
#define HOTEL_UNION_FIND_H

/* =============================================================
 *  union_find.h - Disjoint Set Union (DSU / Union-Find).
 *
 *  Papel no sistema: rastrear "cadeias de tarefas" (lineage). Quando
 *  uma tarefa gera uma tarefa-filha, unimos os ids das duas; assim
 *  conseguimos saber em ~O(1) amortizado se duas tarefas pertencem a
 *  mesma cadeia de geracao e quantas cadeias distintas existem.
 *
 *  Otimizacoes classicas implementadas: uniao por rank + compressao de
 *  caminho, dando complexidade quase-constante (inverso de Ackermann).
 *
 *  Par de comparacao (Secao 6): naive_components, que responde a MESMA
 *  pergunta de conectividade refazendo uma BFS a cada consulta.
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UnionFind UnionFind;

UnionFind* uf_create(int n);   /* n elementos: 0..n-1, cada um seu proprio conjunto */
void       uf_destroy(UnionFind* uf);

int  uf_find(UnionFind* uf, int x);          /* representante do conjunto de x */
void uf_union(UnionFind* uf, int a, int b);  /* une os conjuntos de a e b */
int  uf_connected(UnionFind* uf, int a, int b); /* 1 se no mesmo conjunto */
int  uf_count(const UnionFind* uf);          /* numero de conjuntos distintos */

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_UNION_FIND_H */
