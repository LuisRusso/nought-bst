#include <stdlib.h>
#include <assert.h>
#include <malloc.h>
#include "alloc.h"

struct memStats memStats = {0, 0, 0};

static inline void account(void *p, int sign)
{
  if(NULL == p) return;
  memStats.usable += sign * (int64_t)malloc_usable_size(p);
  memStats.chunks += sign;
  if(0 < sign){
    int64_t h = memHeld();
    if(memStats.peak < h) memStats.peak = h;
  }
}

int64_t memHeld(void)
{
  return memStats.usable + memStats.chunks * (int64_t)ALLOC_HEADER;
}

void memResetPeak(void)
{
  memStats.peak = memHeld();
}

void *xmalloc(size_t n)
{
  void *p = malloc(n);
  assert((NULL != p || 0 == n) && "Out of memory");
  account(p, +1);
  return p;
}

void *xrealloc(void *p, size_t n)
{
  if(0 == n){ /* realloc(p, 0) is implementation defined */
    xfree(p);
    return NULL;
  }
  account(p, -1);
  void *q = realloc(p, n);
  assert(NULL != q && "Out of memory");
  account(q, +1);
  return q;
}

void xfree(void *p)
{
  account(p, -1);
  free(p);
}

void *xalignedAlloc(size_t alignment, size_t n)
{
  /* aligned_alloc requires n to be a multiple of alignment */
  n = (n + alignment - 1) / alignment * alignment;
  void *p = aligned_alloc(alignment, n);
  assert(NULL != p && "Out of memory");
  account(p, +1);
  return p;
}
