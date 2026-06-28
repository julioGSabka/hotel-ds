#ifndef HOTEL_CUCKOO_HASH_H
#define HOTEL_CUCKOO_HASH_H

#include "task.h"

/* =============================================================
 *  cuckoo_hash.h - Cuckoo Hashing (estrutura "otimizada", fora da
 *  ementa) para lookup por id.
 *
 *  Ideia: duas tabelas com duas funcoes de hash distintas. Cada
 *  chave mora em UMA das duas posicoes possiveis, entao a busca e
 *  O(1) de PIOR caso (no maximo 2 sondagens) - vantagem sobre a
 *  hash com chaining, cujo pior caso degrada com colisoes.
 *
 *  Custo: a insercao pode "expulsar" (kick) a chave que ocupa o
 *  ninho e reposiciona-la na outra tabela; se entrar em ciclo,
 *  fazemos rehash (reconstrucao). Expomos a contagem de rehashes
 *  como metrica comparavel a taxa de colisao da hash table.
 *
 *  Par de comparacao (Secao 6): HashTable (chaining) - MESMO
 *  problema de lookup por chave inteira.
 * ============================================================= */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CuckooHash CuckooHash;

CuckooHash* cuckoo_create(int capacity);  /* capacidade por tabela */
void        cuckoo_destroy(CuckooHash* c);

int   cuckoo_put(CuckooHash* c, int id, Task* t); /* 1 ok (pode rehash); 0 erro */
Task* cuckoo_get(const CuckooHash* c, int id);    /* NULL se ausente */
int   cuckoo_remove(CuckooHash* c, int id);       /* 1 se removeu, 0 se ausente */

int   cuckoo_size(const CuckooHash* c);
long  cuckoo_rehashes(const CuckooHash* c);        /* reconstrois de tabela */
long  cuckoo_kicks(const CuckooHash* c);           /* expulsoes (colisoes) de insercao */

#ifdef __cplusplus
}
#endif

#endif /* HOTEL_CUCKOO_HASH_H */
