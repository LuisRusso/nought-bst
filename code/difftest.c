/*
 * Randomized differential test. Runs sequences of operations on the data
 * structure (through dict.h) and on a reference set, compares every query
 * and checks the invariants of the structure periodically.
 *
 * Usage: difftest [seed=S] [ops=N] [U=U] [check=C] [param=value ...]
 * Exit status 0 means that every test passed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "key.h"
#include "dict.h"
#include "alloc.h"

static uint64_t rngState = 88172645463325252ULL;
static uint64_t rng(void) /* xorshift64* */
{
  rngState ^= rngState >> 12;
  rngState ^= rngState << 25;
  rngState ^= rngState >> 27;
  return rngState * 2685821657736338717ULL;
}

static inline uint32_t gcd(uint32_t a, uint32_t b)
{
  while(0 != b){ uint32_t r = a % b; a = b; b = r; }
  return a;
}

static void randomKey(struct key *k)
{
#if defined(KEY_FRACTION)
  do {
    k->num = 1 + rng() % 1000;
    k->denum = 1 + rng() % 1000;
    uint32_t g = gcd(k->num, k->denum);
    k->num /= g; k->denum /= g;
  } while(0);
#elif defined(KEY_U32)
  k->v = rng() % 100000;
#else
  k->v = rng() % 100000 + ((rng() & 1) ? 0 : (1ULL << 40));
#endif
}

static int cmpKey(const void *a, const void *b) { return Ecmp(a, b); }

static uint32_t U;            /* universe size */
static struct key *uni;       /* sorted universe, distinct keys */
static bool *in;              /* reference set */
static uint64_t inN;          /* reference size */
static uint64_t checkEvery;   /* invariant check period */
static uint64_t opCount = 0;

static void fail(const char *msg, uint32_t id)
{
  fprintf(stderr, "FAIL %s (%s) at op %llu key ", dictName, msg,
          (unsigned long long)opCount);
  keyPrint(stderr, &uni[id]);
  fprintf(stderr, "\n");
  exit(1);
}

static void check(void)
{
  uint64_t s = dictCheck();
  if(s != inN){
    fprintf(stderr, "FAIL %s size %llu expected %llu at op %llu\n", dictName,
            (unsigned long long)s, (unsigned long long)inN,
            (unsigned long long)opCount);
    exit(1);
  }
}

static void op(int t, uint32_t id)
{
  struct key k = uni[id]; /* copy, structures must not keep the pointer */
  opCount++;
  switch(t){
  case 0: dictInsert(&k); if(!in[id]){ in[id] = true; inN++; } break;
  case 1: dictDelete(&k); if(in[id]){ in[id] = false; inN--; } break;
  default:
    if(dictFind(&k) != in[id]) fail("find", id);
  }
  if(0 < checkEvery && 0 == opCount % checkEvery) check();
}

static void allFind(void)
{
  for(uint32_t i = 0; i < U; i++) op(2, i);
  check();
}

int main(int argc, char *argv[])
{
  uint64_t seed = 1, ops = 20000;
  U = 300;
  checkEvery = 1;
  for(int a = 1; a < argc; a++){
    char name[64]; double v;
    if(2 != sscanf(argv[a], "%63[^=]=%lf", name, &v)){
      fprintf(stderr, "Bad argument %s\n", argv[a]);
      return 2;
    }
    if(0 == strcmp(name, "seed")) seed = (uint64_t)v;
    else if(0 == strcmp(name, "ops")) ops = (uint64_t)v;
    else if(0 == strcmp(name, "U")) U = (uint32_t)v;
    else if(0 == strcmp(name, "check")) checkEvery = (uint64_t)v;
    else if(!dictParam(name, v)){
      fprintf(stderr, "Unknown parameter %s\n", name);
      return 2;
    }
  }
  rngState ^= seed * 0x9E3779B97F4A7C15ULL;
  if(0 == rngState) rngState = 1;

  /* Distinct random universe, sorted */
  uni = malloc(2*U*sizeof(struct key));
  uint32_t n = 0;
  while(n < U){
    for(uint32_t i = n; i < 2*U; i++) randomKey(&uni[i]);
    qsort(uni, 2*U, sizeof(struct key), cmpKey);
    n = 0;
    for(uint32_t i = 0; i < 2*U; i++)
      if(0 == n || 0 != Ecmp(&uni[n-1], &uni[i])) uni[n++] = uni[i];
    if(n >= U) break;
  }
  /* Keep U keys, chosen uniformly */
  for(uint32_t i = 0; i < U; i++){
    uint32_t j = i + rng() % (n - i);
    struct key t = uni[i]; uni[i] = uni[j]; uni[j] = t;
  }
  qsort(uni, U, sizeof(struct key), cmpKey);
  in = calloc(U, sizeof(bool));

  dictInit(U);

  /* Phase 1: random mixed operations, several mixes */
  double mix[4][2] = {{0.5, 0.3}, {0.3, 0.5}, {0.45, 0.45}, {0.7, 0.1}};
  for(uint64_t i = 0; i < ops; i++){
    double *p = mix[(i / 997) % 4];
    double x = (double)(rng() % 1000000) / 1e6;
    op(x < p[0] ? 0 : (x < p[0]+p[1] ? 1 : 2), rng() % U);
  }
  allFind();

  /* Phase 2: delete everything in random order, querying as we go */
  uint32_t *perm = malloc(U*sizeof(uint32_t));
  for(uint32_t i = 0; i < U; i++) perm[i] = i;
  for(uint32_t i = U; 1 < i; i--){
    uint32_t j = rng() % i, t = perm[i-1]; perm[i-1] = perm[j]; perm[j] = t;
  }
  for(uint32_t i = 0; i < U; i++){
    op(1, perm[i]);
    op(2, perm[(i*7 + 3) % U]);
  }
  allFind();

  /* Phase 3: ascending inserts, descending deletes, re-insertions */
  for(uint32_t i = 0; i < U; i++) op(0, i);
  allFind();
  for(uint32_t i = U; 0 < i; i--) if(0 == i % 3) op(1, i-1);
  allFind();
  for(uint32_t i = 0; i < U; i++) op(0, i);
  for(uint32_t i = 0; i < U; i++) if(1 == i % 2) op(1, i);
  allFind();

  /* Phase 4: churn, delete and re-insert the same keys */
  for(uint64_t i = 0; i < ops/2; i++){
    uint32_t id = rng() % U;
    op(in[id] ? 1 : 0, id);
    op(2, rng() % U);
  }
  allFind();

  /* Absent keys outside the universe */
  for(uint32_t i = 0; i < 200; i++){
    struct key k;
    randomKey(&k);
    struct key *p = bsearch(&k, uni, U, sizeof(struct key), cmpKey);
    if(NULL == p && dictFind(&k)){
      fprintf(stderr, "FAIL %s found absent key\n", dictName);
      return 1;
    }
  }

  dictFinalize();
  printf("OK %s %s seed=%llu U=%u ops=%llu\n", dictName, KEY_NAME,
         (unsigned long long)seed, U, (unsigned long long)opCount);
  free(perm); free(in); free(uni);
  return 0;
}
