#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <math.h>

#include "key.h"
#include "alloc.h"
#include "clrs.h"
#ifdef HYBRID
#include "splay.h"
#endif

#ifndef PURGE_RATIO
#define PURGE_RATIO 0.5 /* Default purge ratio */
#endif

double purgeRatio = PURGE_RATIO;

/* markedArray_DEC : 1 */
struct markedArray {
  array M; /* Array memory, M[2^i] is SentinelT */
  uint32_t n1; /* Number of marked slots in array */
};

typedef struct markedArray *markedArray;

uint32_t m = 0; /* First unavailable level */
markedArray *Ai = NULL;
/* markedArray_DEC : 0 */

#ifdef HYBRID
/* hybrid_DEC : 1 */
double hybridC = 2.0;
uint32_t mp = 0;           /* First level stored as an array */
static splayNode S = NULL; /* Splay tree with the elements below level mp */
static uint32_t sN = 0;    /* Number of elements in S */
/* hybrid_DEC : 0 */
#define sN_VALUE ((double)sN)
#else
#define mp 0
#define sN_VALUE 0.0
#endif

void clrsInitialize(uint32_t nmax)
{
#ifdef HYBRID
  uint32_t L = 0;
  while(L < 31 && (2u << L) <= nmax) L++; /* L = floor(log2 nmax) */
  int64_t d = (int64_t)ceil(hybridC * log2((double)(L < 2 ? 2 : L)));
  mp = (d < (int64_t)L) ? L - (uint32_t)d : 0;
  splayInitialize(1u << mp);
#else
  (void)nmax;
#endif
}

static markedArray
allocA(uint32_t n)
{
  markedArray A = (markedArray)xmalloc(sizeof(struct markedArray));
  A->M = xmalloc((n+1)*sizeof(struct key)); /* SentinelT @ end */
  A->n1 = 0;
  A->M[n] = SentinelT;

  return A;
}

static void
freeA(markedArray A)
{
  xfree(A->M);
  xfree(A);
}

void clrsFinalize(void)
{
  for(uint32_t i = 0; i < m; i++)
    if(NULL != Ai[i])
      freeA(Ai[i]);
  xfree(Ai);
  Ai = NULL;
  m = 0;
#ifdef HYBRID
  splayClear(&S);
  sN = 0;
  splayFinalize();
#endif
}

/* active_fun : 1 */
/* True if position k of M holds an active key, i.e., it is not a marker
   and it is not one of the keys of a Sentinel2 or Sentinel3 group. */
static inline bool isActive(array M, uint32_t k)
{
  if(isMarker(&M[k])) return false;
  if(1 <= k && (Equal(&M[k-1], &Sentinel2) || Equal(&M[k-1], &Sentinel3)))
    return false;
  if(2 <= k && Equal(&M[k-2], &Sentinel3)) return false;
  return true;
}
/* active_fun : 0 */

/* find_fun : 1 */
static bool coreFindF(key f, uint32_t *i, uint32_t *k)
{
  for(*i = m; mp < *i;){ /* Largest arrays first */
    (*i)--;
    if(NULL != Ai[*i]){
      uint32_t n = 1u<<*i;
      *k = binarySearchM(f, Ai[*i]->M, n);
      if(*k < n && Equal(f, &(Ai[*i]->M[*k])) && isActive(Ai[*i]->M, *k))
        return true;
    }
  }

  return false;
}

bool findF(key f)
{
  uint32_t i, k;
#ifdef HYBRID
  if(splayFind(f, &S)) return true;
#endif
  return coreFindF(f, &i, &k);
}
/* find_fun : 0 */

/* merge_fun : 1 */
/* Merges the arrays of A and B into C. If d is true the marked slots are
   discarded. Otherwise every marked slot is kept and re-encoded in front
   of the next key that is written, using copies of that key. Returns the
   number of slots written into C. */
static uint32_t mergeF(markedArray A, /* input */
                       markedArray B, /* input */
                       markedArray C, /* output */
                       bool d /* True means discard elements */
                       )
{
  key fA = &A->M[0], fB = &B->M[0], fC = &C->M[0];
  uint32_t p = 0; /* Marked slots that are pending */
  key run = fC;   /* Where the slots before the last key start */

  auto void skip(key *X){ /* Skip a marker group, count its slots */
    uint32_t s = markerGroup(*X);
    p += s;
    *X += s;
  }

  auto void pushRun(const struct key *x){ /* Write p marked slots */
    while(0 < p){
      if(1 == p){ *fC++ = Sentinel1; p = 0; }
      else if(3 == p){ *fC++ = Sentinel3; *fC++ = *x; *fC++ = *x; p = 0; }
      else { *fC++ = Sentinel2; *fC++ = *x; p -= 2; }
    }
  }

  auto void pushX(key *X){ /* Write the pending slots and then **X */
    if(d) p = 0;
    run = fC;
    pushRun(*X);
    *fC = **X; fC++;
    (*X)++;
  }

  while(true){
    /* Skip all marked slots */
    if(isMarker(fA)){ skip(&fA); continue; }
    if(isMarker(fB)){ skip(&fB); continue; }
    if(Equal(fA, &SentinelT) && Equal(fB, &SentinelT)) break;

    pushX((0 < Ecmp(fB, fA)) ? &fA : &fB);
  }

  if(!d && 0 < p){ /* Marked slots after the last key */
    if(fC == &C->M[0]) pushRun(&KeyAny); /* No keys at all */
    else { /* Move the last key, and its slots, to the end */
      struct key last = *(--fC);
      p += fC - run;
      fC = run;
      pushRun(&last);
      *fC++ = last;
    }
  }
  *fC = SentinelT;

  C->n1 = d ? 0 : A->n1 + B->n1;
  return fC - &C->M[0];
}
/* merge_fun : 0 */

/* collect_fun : 1 */
/* Merges the c sorted keys of F with the arrays A_from, ..., A_{to-1},
   which are removed from the structure. Returns the resulting array and
   its number of slots in *n. If z is true marked slots are discarded. */
static markedArray collect(array F, uint32_t c, uint32_t from, uint32_t to,
                           bool z, uint32_t *n)
{
  uint32_t total = c;
  for(uint32_t j = from; j < to; j++)
    if(NULL != Ai[j]) total += 1u<<j;

  markedArray M[2];
  M[0] = allocA(total);
  M[1] = allocA(total);

  markedArray *N = &M[0], *B = &M[1]; /* New names */

  *n = c;
  memcpy((*N)->M, F, c*sizeof(struct key));
  (*N)->M[c] = SentinelT;

  for(uint32_t j = from; j < to; j++){
    if(NULL != Ai[j]){
      markedArray *t = B; B = N; N = t; /* Swap names */

      *n = mergeF(*B, Ai[j], *N, z);
      freeA(Ai[j]);
      Ai[j] = NULL;
    }
  }
  freeA(*B);

  return *N;
}
/* collect_fun : 0 */

/* Makes sure that level i exists */
static void ensureLevel(uint32_t i)
{
  if(i < m) return;
  Ai = xrealloc(Ai, (i+1)*sizeof(markedArray));
  while(m <= i) Ai[m++] = NULL;
}

/* insert_fun : 1 */
void insertF(key f)
{
  if(findF(f)) return; /* Element already exists */

#ifdef HYBRID
  splayInsert(f, &S);
  sN++;
  if(sN < (1u<<mp)) return;

  /* The splay tree is full, it becomes an array of level mp */
  array F = xmalloc(sN*sizeof(struct key));
  uint32_t c = splayToArray(S, F);
  splayClear(&S);
  sN = 0;
#else
  array F = f;
  uint32_t c = 1;
#endif

  uint32_t i = mp;
  while(i < m && NULL != Ai[i]) i++;
  ensureLevel(i);

  uint32_t n;
  Ai[i] = collect(F, c, mp, i, false, &n);
  assert(1u<<i == n && "Insertion failure");

#ifdef HYBRID
  xfree(F);
#endif
}
/* insert_fun : 0 */

/* mark_fun : 1 */
static void markDelete(markedArray A, uint32_t n, uint32_t k)
{
  A->n1++; /* Increase deleted elements */

  if(1 <= k && Equal(&(A->M[k-1]), &Sentinel1)){
    A->M[k-1] = Sentinel2;
    return;
  }

  if(k+1 < n && Equal(&(A->M[k+1]), &Sentinel1)){
    A->M[k+1] = A->M[k];
    A->M[k] = Sentinel2;
    return;
  }

  if(k+1 < n && Equal(&(A->M[k+1]), &Sentinel2)){
    A->M[k+1] = A->M[k];
    A->M[k] = Sentinel3;
    return;
  }

  if(k+1 < n && Equal(&(A->M[k+1]), &Sentinel3)){
    A->M[k+1] = A->M[k];
    A->M[k] = Sentinel2;
    A->M[k+2] = Sentinel2;
    return;
  }

  A->M[k] = Sentinel1;
}
/* mark_fun : 0 */

/* divide_fun : 1 */
/* Splits the n keys of C into arrays whose sizes are the powers of two
   of the binary representation of n. */
static void divide(markedArray C, uint32_t n)
{
  array F = C->M;
  uint32_t i = 0;
  while(i < 32 && (1u<<i) <= n) i++;

  while(mp < i){
    i--;
    if((1u<<i) <= n){
      ensureLevel(i);
      Ai[i] = allocA(1u<<i);
      memcpy(&Ai[i]->M[0], F, (1u<<i)*sizeof(struct key));
      F += 1u<<i;
      n -= 1u<<i;
    }
  }

#ifdef HYBRID
  S = splayBuild(F, n); /* The remainder goes to the splay tree */
  sN = n;
#else
  assert(0 == n);
#endif

  freeA(C);
}
/* divide_fun : 0 */

/* purge_fun : 1 */
/* Removes the marked slots of the levels below to */
static void purge(uint32_t to)
{
#ifdef HYBRID
  array F = xmalloc((sN+1)*sizeof(struct key));
  uint32_t c = splayToArray(S, F);
  splayClear(&S);
  sN = 0;
#else
  array F = NULL;
  uint32_t c = 0;
#endif

  uint32_t n;
  markedArray C = collect(F, c, mp, to, true, &n);
  divide(C, n);
  xfree(F);

  if(0 < m && NULL == Ai[m-1]){
    while(0 < m && NULL == Ai[m-1]) m--;
    Ai = xrealloc(Ai, m*sizeof(markedArray));
  }
}
/* purge_fun : 0 */

/* delete_fun : 1 */
/* Purges the largest prefix of levels with too many marked slots */
static void purgeCheck(void)
{
  double n = sN_VALUE; /* Total amount of slots */
  double n1 = 0; /* Total number of marked slots */
  uint32_t to = 0;
  for(uint32_t i = mp; i < m; i++){
    if(NULL != Ai[i]){
      n += 1u<<i;
      n1 += Ai[i]->n1;
      if(n1 >= n*purgeRatio) to = i+1;
    }
  }

  if(0 < to) purge(to);
}

void deleteF(key f)
{
#ifdef HYBRID
  if(splayDelete(f, &S)){ sN--; purgeCheck(); return; }
#endif

  uint32_t i, k;
  if(!coreFindF(f, &i, &k)) return; /* Not Found */
  markDelete(Ai[i], 1u<<i, k);
  purgeCheck();
}
/* delete_fun : 0 */

void clrsStats(struct clrsStats *s)
{
  memset(s, 0, sizeof(*s));
  s->levels = m;
  for(uint32_t i = mp; i < m; i++)
    if(NULL != Ai[i]){
      s->arrays++;
      s->marked += Ai[i]->n1;
      s->active += (1u<<i) - Ai[i]->n1;
      s->keyBytes += ((1u<<i) + 1)*sizeof(struct key);
    }
#ifdef HYBRID
  s->bstNodes = sN;
  s->active += sN;
  s->bstBytes = sN * splayNodeSize();
#endif
}

/* Checks the invariants of one array, returns the number of active keys */
static uint32_t checkArray(markedArray A, uint32_t n)
{
  array M = A->M;
  uint32_t marked = 0, active = 0;
  const struct key *prev = NULL;
  assert(Equal(&M[n], &SentinelT) && "Missing terminator");
  for(uint32_t k = 0; k < n; k++){
    if(isMarker(&M[k])){
      uint32_t s = markerGroup(&M[k]);
      marked += s;
      /* Markers are never consecutive */
      assert(!isMarker(&M[k+1]) && "Consecutive markers");
      assert(k + s <= n && "Marker group out of bounds");
      for(uint32_t j = 1; j < s; j++)
        assert(keyValid(&M[k+j]) && "Marker group without keys");
    } else {
      assert(keyValid(&M[k]) && "Invalid key");
      if(NULL != prev) assert(Ecmp(prev, &M[k]) <= 0 && "Out of order");
      if(isActive(M, k)){
        active++;
        if(NULL != prev && isActive(M, prev - M))
          assert(Ecmp(prev, &M[k]) < 0 && "Repeated active keys");
      } else if(NULL != prev && isActive(M, prev - M))
        assert(Ecmp(prev, &M[k]) < 0 && "Marked copy after active key");
      prev = &M[k];
    }
  }
  assert(marked == A->n1 && "Wrong marked count");
  assert(active + marked == n && "Wrong slot count");
  return active;
}

uint64_t clrsCheck(void)
{
  uint64_t active = 0;
  double n = sN_VALUE, n1 = 0;
  for(uint32_t i = 0; i < m; i++){
    if(i + 1 <= mp) assert(NULL == Ai[i] && "Array below mp");
    if(NULL != Ai[i]){
      active += checkArray(Ai[i], 1u<<i);
      n += 1u<<i;
      n1 += Ai[i]->n1;
      assert((0 == n1 || n1 < n*purgeRatio) && "Prefix invariant violated");
    }
  }
  if(0 < m) assert(NULL != Ai[m-1] && "Empty last level");
#ifdef HYBRID
  assert(sN < (1u<<mp) && "Splay tree too large");
  assert(splayCheck(S) == sN && "Wrong splay size");
  active += sN;
#endif
  return active;
}

void
printStruct(FILE *out)
{
  fprintf(out, "%u\n", m);
  for(uint32_t i = 0; i < m; i++){
    if(NULL == Ai[i])
      fprintf(out, "0\n");
    else{
      fprintf(out, "%u %u ", 1u<<i, Ai[i]->n1);
      for(uint32_t j = 0; j <= 1u<<i; j++){
        keyPrint(out, &Ai[i]->M[j]);
        fputc(' ', out);
      }
      fputc('\n', out);
    }
  }
}

/* TikZ representation of the arrays, used for the figures of the paper.
   Marker cells are black, marked keys are written in white over black. */
void
tikzStruct(FILE *out)
{
  double w = 0.6;  /* cell width */
  double h = 0.8;  /* cell height */
  double s = 0.3;  /* vertical space between arrays */

  fprintf(out, "%% Generated by clrs.c, do not edit\n");
  fprintf(out, "\\begin{tikzpicture}[font=\\small]\n");
  for(uint32_t i = 0; i < m; i++){
    double y = -(i*(h+s));
    double x0 = 1.0;
    uint32_t n = 1u<<i;
    fprintf(out, "  \\node[anchor=west] at (0,%.2f) {$A_{%u}$:};\n", y - h/2, i);
    if(NULL != Ai[i]){
      array M = Ai[i]->M;
      for(uint32_t j = 0; j < n; j++){
        double x = x0 + j*w;
        bool black = isMarker(&M[j]) || !isActive(M, j);
        if(black)
          fprintf(out, "  \\fill (%.2f,%.2f) rectangle (%.2f,%.2f);\n",
                  x, y, x+w, y-h);
        if(isMarker(&M[j])) continue;
        fprintf(out, "  \\node%s at (%.2f,%.2f) {",
                black ? "[text=white, font=\\small\\bfseries]" : "",
                x + w/2, y - h/2);
        keyTikz(out, &M[j]);
        fprintf(out, "};\n");
      }
      for(uint32_t j = 1; j < n; j++)
        fprintf(out, "  \\draw[%s] (%.2f,%.2f) -- (%.2f,%.2f);\n",
                (isMarker(&M[j-1]) || !isActive(M, j-1)) &&
                (isMarker(&M[j]) || !isActive(M, j)) ? "white" : "black",
                x0 + j*w, y, x0 + j*w, y-h);
    }
    fprintf(out, "  \\draw[rounded corners=2pt] (%.2f,%.2f) rectangle (%.2f,%.2f);\n",
            x0, y, x0 + n*w, y-h);
  }
  fprintf(out, "\\end{tikzpicture}\n");
}
