#ifndef _CLRS_H
#define _CLRS_H

#include <stdio.h>
#include "key.h"

/*
 * The 0BST: the dynamic binary search structure of CLRS (Problem 17-2),
 * i.e., the logarithmic method of Bentley and Saxe, with deletions marked
 * by the three sentinel technique.
 *
 * When compiled with -DHYBRID the levels below mp are replaced by a splay
 * tree (the hybrid 0BST, H0BST).
 *
 * The structure is a global object, there is a single instance.
 */

extern double purgeRatio; /* r: purge when marked >= r * slots */
#ifdef HYBRID
extern double hybridC;    /* mp = L - ceil(c log L), L = floor(log nmax) */
extern uint32_t mp;       /* Arrays exist only for levels >= mp */
#endif

/* Must be called before the first operation, nmax is a hint of the
   maximum number of elements (used only by the hybrid version). */
void clrsInitialize(uint32_t nmax);
void clrsFinalize(void);

bool findF(key f);
void insertF(key f);
void deleteF(key f);

struct clrsStats {
  uint64_t active;   /* n0, active elements */
  uint64_t marked;   /* n1, deleted slots still in the arrays */
  uint64_t levels;   /* m */
  uint64_t arrays;   /* non empty levels */
  uint64_t bstNodes; /* elements in the splay tree (hybrid only) */
  uint64_t keyBytes; /* bytes of array slots (active and marked) */
  uint64_t bstBytes; /* bytes of splay nodes in use (hybrid only) */
};
void clrsStats(struct clrsStats *s);

/* Checks every invariant, aborts on failure. Returns n0. */
uint64_t clrsCheck(void);

void printStruct(FILE *out);
void tikzStruct(FILE *out);

#endif /* _CLRS_H */
