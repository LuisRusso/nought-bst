/* Adapter for a sorted array baseline: binary search for queries and
   memmove for updates. The capacity doubles when the array is full and
   halves when it is a quarter full. */
#include <string.h>
#include "dict.h"
#include "alloc.h"

const char *dictName = "Sorted";

static array A = NULL;
static uint32_t n = 0, cap = 0;

static void resize(uint32_t c)
{
  cap = c;
  A = xrealloc(A, (size_t)cap * sizeof(struct key));
}

void dictInit(uint32_t nmax) { (void)nmax; A = NULL; n = cap = 0; }

bool dictFind(key f)
{
  uint32_t p = binarySearch(f, A, n);
  return p < n && Equal(&A[p], f);
}

void dictInsert(key f)
{
  uint32_t p = binarySearch(f, A, n); /* largest p with A[p] <= f, or n */
  if(p < n && Equal(&A[p], f)) return;
  p = (p == n) ? 0 : p + 1; /* insertion position */
  if(n == cap) resize(0 == cap ? 16 : 2*cap);
  memmove(&A[p+1], &A[p], (size_t)(n - p) * sizeof(struct key));
  A[p] = *f;
  n++;
}

void dictDelete(key f)
{
  uint32_t p = binarySearch(f, A, n);
  if(!(p < n && Equal(&A[p], f))) return;
  memmove(&A[p], &A[p+1], (size_t)(n - p - 1) * sizeof(struct key));
  n--;
  if(16 < cap && n <= cap/4) resize(cap/2);
}

void dictFinalize(void) { xfree(A); A = NULL; n = cap = 0; }

uint64_t dictCheck(void)
{
  for(uint32_t i = 1; i < n; i++)
    if(0 <= Ecmp(&A[i-1], &A[i])) return UINT64_MAX;
  return n;
}

void dictSpace(struct dictSpace *s)
{
  s->keyBytes = (uint64_t)n * sizeof(struct key);
  s->ovhBytes = (uint64_t)(cap - n) * sizeof(struct key) + 2*sizeof(uint32_t) + sizeof(void *);
  s->poolBytes = 0;
}

bool dictParam(const char *name, double value)
{
  (void)name; (void)value;
  return false;
}
