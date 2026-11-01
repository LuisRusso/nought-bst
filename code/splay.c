#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>

#include "key.h"
#include "pool.h"
#include "splay.h"

/* Structure for a Splay Tree Node */
/* node_struct : 1 */
struct splayNode {
  struct key f;
  splayNode smaller;
  splayNode larger;
};
/* node_struct : 0 */

typedef splayNode node;

/* Using the notation on page 668 of the splay tree paper

  Zig:

L  x  R       L  y   R
  / \    ->         /
 y   B             x
                    \
                     B


  ZigZig:

L    x  R       L  z   R
    / \    ->         /
   y   B             y
  / \                 \
 z   C                 x
                      / \
                     C   B

  ZigZag:

L    x  R       L   z   R
    / \    ->    \     /
   y   B          y   x
  / \            /     \
 A   z          A       B

*/

static struct pool nodePool;

void splayInitialize(uint32_t n)
{
  poolInit(&nodePool, sizeof(struct splayNode), (size_t)n + 1);
}

void splayFinalize(void)
{
  poolFree(&nodePool);
}

size_t splayPoolBytes(void) { return poolBytes(&nodePool); }
size_t splayNodeSize(void) { return sizeof(struct splayNode); }
size_t splayLive(void) { return nodePool.live; }

 /* Top-Down Splaying Function */
/* splay_fun : 1 */
static node splay(key f, node x)
{
  if (NULL == x) return NULL;

  node L = NULL, R = NULL, *Lmax = &L, *Rmin = &R;

  auto void zig(void){
    *Rmin = x;
    Rmin = &(x->smaller);
    x = *Rmin;
    *Rmin = NULL;
  }

  auto void zag(void)
  {
    *Lmax = x;
    Lmax = &(x->larger);
    x = *Lmax;
    *Lmax = NULL;
  }

  while (true) {
    int c1 = Ecmp(&x->f, f); /* First choice */
    if(0 == c1) break; /* Found f */
    node y = (0 < c1) ? x->smaller : x->larger;
    if(NULL == y) break;
    /* Structure of previous information */
    struct {node x; node *Lmax; node *Rmin;} Pr = {x, Lmax, Rmin};
    if(0 < c1) zig(); else zag();

    int c2 = Ecmp(&y->f, f); /* Second choice */
    if(0 == c2) break; /* Found f */

    node z = (0 < c2) ? y->smaller : y->larger;
    if(NULL == z) break;

    if(c1 == c2){ /* ZigZig or ZagZag */
      if(0 < c2){ /* ZigZig */
        *Rmin = y->larger;
        y->larger = Pr.x;
        Rmin = Pr.Rmin;
      } else { /* ZagZag */
        *Lmax = y->smaller;
        y->smaller = Pr.x;
        Lmax = Pr.Lmax;
      }
    }
    if(0 < c2) zig(); else zag();
  }

  *Lmax = x->smaller; *Rmin = x->larger; /* Final division */
  x->smaller = L; x->larger = R; /* Assemble the tree */

  return x;
}
/* splay_fun : 0 */

bool splayFind(key f, node *root)
{
  if(NULL == *root) return false;

  *root = splay(f, *root);
  return Equal(&(*root)->f, f);
}

bool splayInsert(key f, node *root)
{
  if(splayFind(f, root)) return false; /* Already exists */

  node new = poolGet(&nodePool);
  new->f = *f;
  new->smaller = new->larger = NULL;

  if(NULL != *root) {
    node r = *root;
    if(0 < Ecmp(&r->f, f)){
      new->larger = r;
      new->smaller = r->smaller;
      r->smaller = NULL;
    } else {
      new->smaller = r;
      new->larger = r->larger;
      r->larger = NULL;
    }
  }

  *root = new;
  return true;
}

bool splayDelete(key f, node *root)
{
  if(!splayFind(f, root)) return false; /* Not in the tree */

  node r = *root;
  node newRoot;
  if (NULL == r->smaller)
    newRoot = r->larger;
  else {
    newRoot = splay(f, r->smaller); /* Maximum of the smaller tree */
    newRoot->larger = r->larger;
  }

  poolPut(&nodePool, r);
  *root = newRoot;
  return true;
}

uint32_t splayToArray(node root, array A)
{
  /* Morris in-order traversal: splay trees may be very deep, so we avoid
     recursion and stacks. Temporary threads are removed as we go. */
  uint32_t n = 0;
  node x = root;
  while(NULL != x){
    if(NULL == x->smaller){
      A[n++] = x->f;
      x = x->larger;
    } else {
      node p = x->smaller;
      while(NULL != p->larger && x != p->larger) p = p->larger;
      if(NULL == p->larger){ /* Create thread and descend */
        p->larger = x;
        x = x->smaller;
      } else { /* Remove thread and visit */
        p->larger = NULL;
        A[n++] = x->f;
        x = x->larger;
      }
    }
  }
  return n;
}

/* Recursion depth is bounded by the depth of the tree, which may be
   linear in a splay tree, so we free nodes iteratively by rotations. */
void splayClear(node *root)
{
  node x = *root;
  while(NULL != x){
    if(NULL != x->smaller){ /* Rotate right */
      node y = x->smaller;
      x->smaller = y->larger;
      y->larger = x;
      x = y;
    } else {
      node next = x->larger;
      poolPut(&nodePool, x);
      x = next;
    }
  }
  *root = NULL;
}

node splayBuild(array A, uint32_t n)
{
  if(0 == n) return NULL;
  node u = poolGet(&nodePool);
  u->f = A[n/2];
  u->smaller = splayBuild(A, n/2);
  u->larger = splayBuild(&A[n/2+1], n - n/2 - 1);
  return u;
}

static uint32_t checkR(node x, key lo, key hi)
{
  if(NULL == x) return 0;
  if(NULL != lo) assert(Ecmp(lo, &x->f) < 0 && "Splay order");
  if(NULL != hi) assert(Ecmp(&x->f, hi) < 0 && "Splay order");
  return 1 + checkR(x->smaller, lo, &x->f) + checkR(x->larger, &x->f, hi);
}

uint32_t splayCheck(node root)
{
  return checkR(root, NULL, NULL);
}
