#ifndef HOTEL_HASH_TABLE_H
#define HOTEL_HASH_TABLE_H

#include "task.h"

/* =============================================================
 *  hash_table.h - tabela hash com tratamento de colisao por
 *  encadeamento (chaining).
 *
 *  Papel no sistema: indice O(1) medio de tarefas por id, para
 *  localizar uma Task* rapidamente em qualquer ponto do sistema.
 *
 *  Par de comparacao (Secao 6): Cuckoo Hashing resolve o MESMO
 *  problema (lookup por chave inteira), permitindo benchmark justo.
 *  Por isso expomos a metrica de colisoes, comparavel com os
 *  rehashes do cuckoo.
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HashTable HashTable;

HashTable* hash_table_create(int num_buckets);
void       hash_table_destroy(HashTable* ht);

/* Insere/atualiza o par (id -> t). Se o id ja existir, o ponteiro
 * e substituido (nao duplica). */
void  hash_table_put(HashTable* ht, int id, Task* t);
Task* hash_table_get(const HashTable* ht, int id);   /* NULL se ausente */
int   hash_table_remove(HashTable* ht, int id);      /* 1 se removeu, 0 se ausente */

int   hash_table_size(const HashTable* ht);
/* Metrica: numero de colisoes acumuladas nas insercoes (toda vez
 * que um bucket ja tinha pelo menos um elemento). */
long  hash_table_collisions(const HashTable* ht);

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_HASH_TABLE_H */
