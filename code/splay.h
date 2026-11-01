#ifndef _SPLAY_H
#define _SPLAY_H

#include <stddef.h>
#include "key.h"

/* Top-down splay tree, used as a pointer based baseline and as the top
   part of the hybrid 0BST. Implementation assumes no duplicates. */

typedef struct splayNode *splayNode;

/* Reserves space for at most n nodes */
void splayInitialize(uint32_t n);
void splayFinalize(void);

/* Returns true if f is in the tree rooted at *root (which is splayed) */
bool splayFind(key f, splayNode *root);
/* Inserts f, returns false if it already existed */
bool splayInsert(key f, splayNode *root);
/* Deletes f, returns false if it did not exist */
bool splayDelete(key f, splayNode *root);

/* Writes the elements in order into A, returns the number of elements
   written. The tree is not changed. */
uint32_t splayToArray(splayNode root, array A);
/* Releases every node of the tree */
void splayClear(splayNode *root);
/* Builds a perfectly balanced tree with the n sorted elements of A */
splayNode splayBuild(array A, uint32_t n);

/* Bytes of the node pool that are in use (touched) and node size */
size_t splayPoolBytes(void);
size_t splayNodeSize(void);
size_t splayLive(void);

/* Checks the order of the tree, returns its size */
uint32_t splayCheck(splayNode root);

#endif /* _SPLAY_H */
