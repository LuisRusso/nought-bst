/* Adapter for a red-black tree baseline in C: the RB_* macros of FreeBSD
   <sys/tree.h> (third_party/bsd/tree.h). Every node is allocated with
   malloc, as in std::set. Used where the C++ library is not available
   (the 32-bit builds). */
#include <stdint.h>
#include <stddef.h>
#ifndef __uintptr_t
#define __uintptr_t uintptr_t
#endif
#ifndef __unused
#define __unused __attribute__((unused))
#endif
#ifndef __inline
#define __inline inline
#endif
#ifndef __typeof
#define __typeof __typeof__
#endif
#include "third_party/bsd/tree.h"

#include "dict.h"
#include "alloc.h"

const char *dictName = "RB";

struct rbNode {
  struct key f;
  RB_ENTRY(rbNode) link;
};

static int rbCmp(struct rbNode *a, struct rbNode *b)
{
  return Ecmp(&a->f, &b->f);
}

RB_HEAD(rbTree, rbNode);
RB_GENERATE_STATIC(rbTree, rbNode, link, rbCmp)

static struct rbTree root = RB_INITIALIZER(&root);
static uint64_t size = 0;

void dictInit(uint32_t nmax) { (void)nmax; RB_INIT(&root); size = 0; }

bool dictFind(key f)
{
  struct rbNode q;
  q.f = *f;
  return NULL != RB_FIND(rbTree, &root, &q);
}

void dictInsert(key f)
{
  struct rbNode *n = xmalloc(sizeof(struct rbNode));
  n->f = *f;
  if(NULL != RB_INSERT(rbTree, &root, n)) xfree(n); /* Already there */
  else size++;
}

void dictDelete(key f)
{
  struct rbNode q, *n;
  q.f = *f;
  n = RB_FIND(rbTree, &root, &q);
  if(NULL != n){
    RB_REMOVE(rbTree, &root, n);
    xfree(n);
    size--;
  }
}

void dictFinalize(void)
{
  struct rbNode *n, *t;
  RB_FOREACH_SAFE(n, rbTree, &root, t){
    RB_REMOVE(rbTree, &root, n);
    xfree(n);
  }
  size = 0;
}

uint64_t dictCheck(void)
{
  uint64_t c = 0;
  struct rbNode *n, *p = NULL;
  RB_FOREACH(n, rbTree, &root){
    if(NULL != p && 0 <= Ecmp(&p->f, &n->f)) return UINT64_MAX;
    p = n;
    c++;
  }
  return c;
}

void dictSpace(struct dictSpace *s)
{
  s->keyBytes = size * sizeof(struct key);
  s->ovhBytes = size * (sizeof(struct rbNode) - sizeof(struct key));
  s->poolBytes = 0;
}

bool dictParam(const char *name, double value)
{
  (void)name; (void)value;
  return false;
}
