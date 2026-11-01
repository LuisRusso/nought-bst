#ifndef _KEY_H
#define _KEY_H

/*
 * Key type used by all the data structures.
 *
 * The key type is chosen at compile time:
 *   -DKEY_FRACTION (default) positive fractions num/denum, two 32-bit words
 *   -DKEY_U32                32-bit unsigned integers
 *   -DKEY_U64                64-bit unsigned integers
 *
 * Every key type reserves four values that are not part of the universe.
 * Three of them are the deletion sentinels used by the 0BST (clrs.c) and
 * the fourth (SentinelT) terminates every array and is larger than every
 * key.  For fractions the reserved values have denominator 0, for integers
 * they are the four largest values of the type.  Fractions must be stored
 * in reduced form, i.e., gcd(num, denum) = 1.
 */

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

/* key_struct : 1 */
#if defined(KEY_U32)
struct key { uint32_t v; };
#define KEY_NAME "u32"
#elif defined(KEY_U64)
struct key { uint64_t v; };
#define KEY_NAME "u64"
#else
#ifndef KEY_FRACTION
#define KEY_FRACTION
#endif
struct key {
  uint32_t num;   /* Numerator */
  uint32_t denum; /* Denominator */
};
#define KEY_NAME "fraction"
#endif

#ifndef __cplusplus
typedef struct key *key;
typedef key array;
#endif
/* key_struct : 0 */

/* Reserved values */
#if defined(KEY_U32)
#define KEY_TOP UINT32_MAX
#define KEY_INIT(x) { (x) }
#elif defined(KEY_U64)
#define KEY_TOP UINT64_MAX
#define KEY_INIT(x) { (x) }
#endif

#if defined(KEY_FRACTION)
static const struct key Sentinel1 = {1, 0};
static const struct key Sentinel2 = {2, 0};
static const struct key Sentinel3 = {3, 0};
static const struct key SentinelT = {4, 0};
static const struct key KeyAny    = {0, 1}; /* Any key, used as filler */
#else
static const struct key Sentinel1 = { KEY_TOP - 3 };
static const struct key Sentinel2 = { KEY_TOP - 2 };
static const struct key Sentinel3 = { KEY_TOP - 1 };
static const struct key SentinelT = { KEY_TOP };
static const struct key KeyAny    = { 0 };
#endif

/* Representation equality, also used to detect sentinels */
static inline bool Equal(const struct key * const f,
                         const struct key * const g)
{
#if defined(KEY_FRACTION)
  return f->num == g->num && f->denum == g->denum;
#else
  return f->v == g->v;
#endif
}

/* Comparator: returns <0 if a<b, 0 if a=b, >0 if a>b. Reserved values are
   larger than every key. */
static inline int Ecmp(const struct key *a, const struct key *b)
{
#if defined(KEY_FRACTION)
  /* Cross multiplication in 64 bits never overflows. A denominator equal
     to 0 represents +infinity, as num > 0 for the reserved values. */
  uint64_t l = (uint64_t)a->num * (uint64_t)b->denum;
  uint64_t r = (uint64_t)b->num * (uint64_t)a->denum;
  return (l > r) - (l < r);
#else
  return (a->v > b->v) - (a->v < b->v);
#endif
}

/* True for Sentinel1, Sentinel2 and Sentinel3 (not for SentinelT) */
static inline bool isMarker(const struct key *a)
{
#if defined(KEY_FRACTION)
  return 0 == a->denum && a->num <= 3;
#else
  return a->v >= KEY_TOP - 3 && a->v != KEY_TOP;
#endif
}

/* Number of array slots covered by the marker group starting at a */
static inline uint32_t markerGroup(const struct key *a)
{
  if(Equal(a, &Sentinel1)) return 1;
  if(Equal(a, &Sentinel2)) return 2;
  return 3;
}

/* True if the key belongs to the universe (is not a reserved value) */
static inline bool keyValid(const struct key *a)
{
#if defined(KEY_FRACTION)
  return 0 != a->denum;
#else
  return a->v < KEY_TOP - 3;
#endif
}

/* I/O helpers used by the command line drivers */
static inline int keyScan(FILE *in, struct key *a)
{
#if defined(KEY_FRACTION)
  return 2 == fscanf(in, "%u/%u", &a->num, &a->denum);
#elif defined(KEY_U32)
  return 1 == fscanf(in, "%u", &a->v);
#else
  unsigned long long x;
  int r = fscanf(in, "%llu", &x);
  a->v = (uint64_t)x;
  return 1 == r;
#endif
}

static inline void keyPrint(FILE *out, const struct key *a)
{
#if defined(KEY_FRACTION)
  fprintf(out, "%u/%u", a->num, a->denum);
#else
  fprintf(out, "%llu", (unsigned long long)a->v);
#endif
}

/* TikZ helper: prints the key in math mode */
static inline void keyTikz(FILE *out, const struct key *a)
{
#if defined(KEY_FRACTION)
  if(1 == a->denum) fprintf(out, "$%u$", a->num);
  else fprintf(out, "$\\frac{%u}{%u}$", a->num, a->denum);
#else
  fprintf(out, "$%llu$", (unsigned long long)a->v);
#endif
}

/* Returns a position in A, see key.c. */
#ifdef __cplusplus
extern "C" {
#endif
uint32_t binarySearch(struct key *f, struct key *A, uint32_t n);
uint32_t binarySearchM(struct key *f, struct key *A, uint32_t n);
#ifdef __cplusplus
}
#endif

#endif /* _KEY_H */
