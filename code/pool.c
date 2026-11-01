#include <assert.h>
#include <sys/mman.h>
#include "pool.h"

void poolInit(struct pool *P, size_t rec, size_t capacity)
{
  if(rec < sizeof(void *)) rec = sizeof(void *);
  if(0 == capacity) capacity = 1;
  size_t bytes = rec * capacity;
  void *p = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  assert(MAP_FAILED != p && "Pool reservation failed");
  P->start = p;
  P->end = P->start + bytes;
  P->rec = rec;
  P->used = 0;
  P->live = 0;
  P->freeList = NULL;
}

void poolFree(struct pool *P)
{
  if(NULL != P->start) munmap(P->start, P->end - P->start);
  P->start = P->end = NULL;
  P->used = P->live = 0;
  P->freeList = NULL;
}

void *poolGet(struct pool *P)
{
  void *r;
  if(NULL != P->freeList){
    r = P->freeList;
    P->freeList = *(void **)r;
  } else {
    assert(P->start + (P->used + 1) * P->rec <= P->end && "Pool exhausted");
    r = P->start + P->used * P->rec;
    P->used++;
  }
  P->live++;
  return r;
}

void poolPut(struct pool *P, void *r)
{
  *(void **)r = P->freeList;
  P->freeList = r;
  P->live--;
}
