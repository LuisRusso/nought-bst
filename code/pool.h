#ifndef _POOL_H
#define _POOL_H

/*
 * A pool of fixed size records stored in one contiguous region of
 * memory. The region is reserved with mmap and its pages are only
 * committed when they are first used, so the pool can be generously
 * sized without wasting physical memory. Freed records are kept in a
 * stack and reused first. The contiguity of the region is what allows
 * isArray() in indirection.c to distinguish node pointers from array
 * pointers.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

struct pool {
  char *start;      /* first byte of the region */
  char *end;        /* one past the last byte of the region */
  size_t rec;       /* record size */
  size_t used;      /* records ever handed out (high water mark) */
  size_t live;      /* records currently in use */
  void *freeList;   /* stack of freed records */
};

void poolInit(struct pool *P, size_t rec, size_t capacity);
void poolFree(struct pool *P);
void *poolGet(struct pool *P);
void poolPut(struct pool *P, void *r);

static inline bool poolContains(const struct pool *P, const void *p)
{
  return (uintptr_t)P->start <= (uintptr_t)p && (uintptr_t)p < (uintptr_t)P->end;
}

/* Bytes of the region that were touched */
static inline size_t poolBytes(const struct pool *P) { return P->used * P->rec; }

#endif /* _POOL_H */
