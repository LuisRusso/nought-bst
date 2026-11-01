#ifndef _ALLOC_H
#define _ALLOC_H

/*
 * Thin wrappers around the C allocator that keep track of the memory that
 * is currently allocated. They are used by every data structure in this
 * directory, so that the benchmarks can report the exact amount of heap
 * memory, its peak and the per chunk overhead.
 *
 *   usable : sum of malloc_usable_size() of the live chunks
 *   chunks : number of live chunks
 *   peak   : maximum of usable + chunks * ALLOC_HEADER observed so far
 *
 * ALLOC_HEADER is the size of the chunk header of the allocator, for glibc
 * this is sizeof(size_t).
 */

#include <stddef.h>
#include <stdint.h>

#define ALLOC_HEADER sizeof(size_t)

struct memStats {
  int64_t usable;   /* bytes usable in live chunks */
  int64_t chunks;   /* number of live chunks */
  int64_t peak;     /* peak of usable + chunks*ALLOC_HEADER */
};

extern struct memStats memStats;

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
void xfree(void *p);
void *xalignedAlloc(size_t alignment, size_t n);

/* Bytes currently held, including chunk headers */
int64_t memHeld(void);
void memResetPeak(void);

#endif /* _ALLOC_H */
