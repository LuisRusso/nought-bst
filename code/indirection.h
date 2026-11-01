#ifndef _INDIRECTION_H
#define _INDIRECTION_H

#include <stdio.h>
#include "key.h"

/* ind_struct : 1 */
typedef struct subTree *subTree;
/* ind_struct : 0 */

/* Implementation assumes no duplicates */

/* Tuning parameters, see indirection.c */
extern uint32_t indThreshold; /* t: sub-trees with fewer elements are arrays */
extern double indAlpha;       /* alpha: weight balance parameter */

/* Reserves space for the nodes of a tree with at most n elements */
void initializePool(uint32_t n);
void freePool(void);

subTree subTreeAlloc(void);
void subTreeFree(subTree t);

/* Returns NULL if f is not present. Otherwise returns pointer to f */
key findF(key f, subTree t);
/* Stores a copy of f in t */
void insertF(key f, subTree t);
/* Removes f from t */
void deleteF(key f, subTree t);

/* Statistics: bytes of keys stored in arrays and nodes, bytes of
   subTree structs, number of nodes and number of arrays. */
struct indStats {
  uint64_t keyBytes, ptrBytes, nodes, arrays, height;
};
void indirectionStats(subTree t, struct indStats *s);
/* Bytes of the node pool that are in use (touched) */
size_t indPoolBytes(void);

/* Checks every invariant, aborts on failure. Returns the size. */
uint32_t indirectionCheck(subTree t);

void cliPrintStruct(subTree t);
void generateTikz(FILE *out, subTree t);

#endif /* _INDIRECTION_H */
