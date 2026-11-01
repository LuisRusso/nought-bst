/*
 * Benchmark driver. Linked with one adapter (dict_*.c), it runs a fixed
 * sequence of phases and prints one CSV line per phase:
 *
 *   insert   insert n distinct random keys, in random order
 *   find+    q successful queries (keys chosen uniformly from the set)
 *   find-    q unsuccessful queries
 *   churn    q/2 rounds of: delete a random key, insert a new key
 *   delete   delete n/2 random keys
 *   drain    delete the remaining keys
 *
 * For each phase it reports the time per operation and the memory used by
 * the structure at the end of the phase: the bytes in live heap chunks,
 * including the allocator headers (heap), the peak of that value during
 * the phase (peak), the bytes of node pools (pool), and the bytes that the
 * structure itself accounts for as keys and as overhead. With glibc it also
 * reports the allocator footprint (arena + mmap) and the free bytes in the
 * arena, i.e., the external fragmentation. The harness allocates its own
 * arrays with mmap, so the malloc heap only contains the structure.
 *
 * When hardware counters are available (perf_event_open) the number of
 * cache misses per operation is also reported. Otherwise run the program
 * under cachegrind with cg=PHASE, see run_experiments.sh.
 *
 * Usage: bench n=N [q=Q] [seed=S] [cg=PHASE] [mmap=BYTES] [param=value ...]
 * mmap=BYTES fixes the mmap threshold of glibc, so that large blocks are
 * always returned to the operating system when they are freed.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <malloc.h>

#include "key.h"
#include "dict.h"
#include "alloc.h"

#ifdef USE_CACHEGRIND
#include <valgrind/cachegrind.h>
#else
#define CACHEGRIND_START_INSTRUMENTATION
#define CACHEGRIND_STOP_INSTRUMENTATION
#endif

#if defined(__has_include)
#if __has_include(<linux/perf_event.h>)
#define HAVE_PERF 1
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#endif
#endif

#ifdef __GLIBC__
#define LIBC_NAME "glibc"
#else
#define LIBC_NAME "other"
#endif

/* ---------- random numbers and keys ---------- */

static uint64_t rngState = 0x2545F4914F6CDD1DULL;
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
  do {
#if defined(KEY_FRACTION)
    k->num = 1 + (uint32_t)(rng() % 0x7FFFFFFF);
    k->denum = 1 + (uint32_t)(rng() % 0x7FFFFFFF);
    uint32_t g = gcd(k->num, k->denum);
    k->num /= g; k->denum /= g;
#elif defined(KEY_U32)
    k->v = (uint32_t)(rng() >> 32);
#else
    k->v = rng();
#endif
  } while(!keyValid(k));
}

static int cmpKey(const void *a, const void *b) { return Ecmp(a, b); }

static void *bigAlloc(size_t bytes) /* outside of the malloc heap */
{
  void *p = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if(MAP_FAILED == p){ perror("mmap"); exit(1); }
  return p;
}

static void shuffle(struct key *A, uint64_t n)
{
  for(uint64_t i = n; 1 < i; i--){
    uint64_t j = rng() % i;
    struct key t = A[i-1]; A[i-1] = A[j]; A[j] = t;
  }
}

/* Fills K with N distinct random keys in random order */
static void distinctKeys(struct key *K, uint64_t N)
{
  uint64_t n = 0;
  while(n < N){
    for(uint64_t i = n; i < N; i++) randomKey(&K[i]);
    qsort(K, N, sizeof(struct key), cmpKey);
    n = 0;
    for(uint64_t i = 0; i < N; i++)
      if(0 == n || 0 != Ecmp(&K[n-1], &K[i])) K[n++] = K[i];
  }
  shuffle(K, N);
}

/* ---------- measurements ---------- */

static double now(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e9 + t.tv_nsec;
}

static long statusKB(const char *field) /* from /proc/self/status */
{
  FILE *f = fopen("/proc/self/status", "r");
  if(NULL == f) return -1;
  char line[256];
  long v = -1;
  size_t l = strlen(field);
  while(NULL != fgets(line, sizeof(line), f))
    if(0 == strncmp(line, field, l)){ sscanf(line + l, ":%ld", &v); break; }
  fclose(f);
  return v;
}

static int pfd[3] = {-1, -1, -1}; /* LLC misses, L1D read misses, instructions */

static void perfOpen(void)
{
#ifdef HAVE_PERF
  struct perf_event_attr a;
  uint64_t cfg[3][2] = {
    {PERF_TYPE_HARDWARE, PERF_COUNT_HW_CACHE_MISSES},
    {PERF_TYPE_HW_CACHE, PERF_COUNT_HW_CACHE_L1D |
                         (PERF_COUNT_HW_CACHE_OP_READ << 8) |
                         (PERF_COUNT_HW_CACHE_RESULT_MISS << 16)},
    {PERF_TYPE_HARDWARE, PERF_COUNT_HW_INSTRUCTIONS}};
  for(int i = 0; i < 3; i++){
    memset(&a, 0, sizeof(a));
    a.size = sizeof(a);
    a.type = cfg[i][0];
    a.config = cfg[i][1];
    a.disabled = 1;
    a.exclude_kernel = 1;
    a.exclude_hv = 1;
    pfd[i] = syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
  }
#endif
}

static void perfStart(void)
{
#ifdef HAVE_PERF
  for(int i = 0; i < 3; i++)
    if(0 <= pfd[i]){
      ioctl(pfd[i], PERF_EVENT_IOC_RESET, 0);
      ioctl(pfd[i], PERF_EVENT_IOC_ENABLE, 0);
    }
#endif
}

static void perfStop(double v[3])
{
  for(int i = 0; i < 3; i++){
    v[i] = -1;
#ifdef HAVE_PERF
    if(0 <= pfd[i]){
      long long c;
      ioctl(pfd[i], PERF_EVENT_IOC_DISABLE, 0);
      if(sizeof(c) == read(pfd[i], &c, sizeof(c))) v[i] = (double)c;
    }
#endif
  }
}

/* ---------- phases ---------- */

static const char *params = "";
static const char *cgPhase = "";
static uint64_t n, q, seed;
static uint64_t size = 0; /* current number of keys in the structure */
static long rss0;         /* RSS before the structure was created, in KB */

static void report(const char *phase, uint64_t ops, double ns, double pc[3])
{
  struct dictSpace s;
  dictSpace(&s);
  long long arena = -1, free_ = -1;
#ifdef __GLIBC__
  struct mallinfo2 mi = mallinfo2();
  arena = (long long)(mi.arena + mi.hblkhd);
  free_ = (long long)mi.fordblks;
#endif
  printf("%s,%s,%u,%s,%llu,%llu,%llu,%s,%s,%llu,%llu,%.2f,"
         "%lld,%lld,%llu,%llu,%llu,%llu,%lld,%lld,%lld,%ld,%ld,"
         "%.3f,%.3f,%.1f\n",
         dictName, KEY_NAME, (unsigned)(8*sizeof(void *)), LIBC_NAME,
         (unsigned long long)n, (unsigned long long)q,
         (unsigned long long)seed, params, phase,
         (unsigned long long)ops, (unsigned long long)size,
         ops ? ns/ops : 0.0,
         (long long)memHeld(), (long long)memStats.peak,
         (unsigned long long)s.poolBytes, (unsigned long long)s.keyBytes,
         (unsigned long long)s.ovhBytes,
         (unsigned long long)memStats.chunks,
         (long long)memStats.usable, arena, free_,
         statusKB("VmRSS") - rss0, statusKB("VmHWM") - rss0,
         pc[0] < 0 ? -1.0 : pc[0]/ops, pc[1] < 0 ? -1.0 : pc[1]/ops,
         pc[2] < 0 ? -1.0 : pc[2]/ops);
  fflush(stdout);
}

#define PHASE(name, count, body) do {                              \
    bool cg_ = 0 == strcmp(cgPhase, name);                         \
    double pc_[3];                                                 \
    memResetPeak();                                                \
    if(cg_) CACHEGRIND_START_INSTRUMENTATION;                      \
    perfStart();                                                   \
    double t0_ = now();                                            \
    body;                                                          \
    double t1_ = now();                                            \
    perfStop(pc_);                                                 \
    if(cg_) CACHEGRIND_STOP_INSTRUMENTATION;                       \
    report(name, count, t1_ - t0_, pc_);                           \
  } while(0)

int main(int argc, char *argv[])
{
  n = 1u << 20;
  q = 0;
  seed = 1;
  static char pbuf[512] = "";
  if(1 == argc || (2 == argc && 0 == strcmp(argv[1], "header"))){
    printf("struct,key,bits,libc,n,q,seed,params,phase,ops,size,ns_per_op,"
           "heap,peak,pool,key_bytes,ovh_bytes,chunks,usable,footprint,"
           "free,rss_kb,hwm_kb,llc_miss,l1d_miss,instr\n");
    return 0;
  }
  for(int a = 1; a < argc; a++){
    char name[64]; char val[64]; double v;
    if(2 != sscanf(argv[a], "%63[^=]=%63s", name, val)){
      fprintf(stderr, "Bad argument %s\n", argv[a]);
      return 2;
    }
    v = atof(val);
    if(0 == strcmp(name, "n")) n = (uint64_t)v;
    else if(0 == strcmp(name, "q")) q = (uint64_t)v;
    else if(0 == strcmp(name, "seed")) seed = (uint64_t)v;
    else if(0 == strcmp(name, "cg")) cgPhase = argv[a] + 3;
    else if(0 == strcmp(name, "mmap")){
      /* Fixed mmap threshold of glibc (disables the dynamic threshold) */
#ifdef M_MMAP_THRESHOLD
      mallopt(M_MMAP_THRESHOLD, (int)v);
#endif
      size_t l = strlen(pbuf);
      snprintf(pbuf + l, sizeof(pbuf) - l, "%s%s=%s", l ? ";" : "", name, val);
    }
    else if(dictParam(name, v)){
      size_t l = strlen(pbuf);
      snprintf(pbuf + l, sizeof(pbuf) - l, "%s%s=%s", l ? ";" : "", name, val);
    } else {
      fprintf(stderr, "Unknown parameter %s\n", name);
      return 2;
    }
  }
  params = pbuf;
  if(0 == q) q = n < (1u<<20) ? n : (1u<<20);
  rngState ^= seed * 0x9E3779B97F4A7C15ULL;

  /* Keys: K[0..n-1] are inserted, K[n..n+q-1] are absent and are used as
     new keys in the churn phase. */
  uint64_t N = n + q;
  struct key *K = bigAlloc(N * sizeof(struct key));
  distinctKeys(K, N);
  uint64_t *P = bigAlloc(q * sizeof(uint64_t)); /* query positions */
  struct key *Q = bigAlloc(q * sizeof(struct key));

  memset(P, 0, q * sizeof(uint64_t)); /* touch the harness memory */
  memset(Q, 0, q * sizeof(struct key));
#ifdef __GLIBC__
  malloc_trim(0); /* return the temporary memory of qsort */
#endif
  perfOpen();
  rss0 = statusKB("VmRSS");
  dictInit((uint32_t)(n + 1));

  PHASE("insert", n, {
      for(uint64_t i = 0; i < n; i++) dictInsert(&K[i]);
      size = n;
    });

  /* Successful queries, gathered in Q so that the harness reads memory
     sequentially */
  for(uint64_t i = 0; i < q; i++) Q[i] = K[rng() % n];
  uint64_t found = 0;
  PHASE("find+", q, {
      for(uint64_t i = 0; i < q; i++) found += dictFind(&Q[i]);
    });
  if(found != q){ fprintf(stderr, "ERROR: %llu of %llu found\n",
                          (unsigned long long)found, (unsigned long long)q); return 1; }

  for(uint64_t i = 0; i < q; i++) Q[i] = K[n + i];
  found = 0;
  PHASE("find-", q, {
      for(uint64_t i = 0; i < q; i++) found += dictFind(&Q[i]);
    });
  if(0 != found){ fprintf(stderr, "ERROR: absent keys found\n"); return 1; }

  /* Churn: K[0..n-1] holds the current set; each round deletes a random
     element and replaces it by a new key. */
  uint64_t rounds = q/2;
  for(uint64_t i = 0; i < rounds; i++) P[i] = rng() % n;
  PHASE("churn", 2*rounds, {
      for(uint64_t i = 0; i < rounds; i++){
        uint64_t j = P[i];
        dictDelete(&K[j]);
        K[j] = K[n + i];
        dictInsert(&K[j]);
      }
    });

  shuffle(K, n);
  uint64_t half = n/2;
  PHASE("delete", half, {
      for(uint64_t i = 0; i < half; i++) dictDelete(&K[i]);
      size = n - half;
    });

  if(n < (1u<<26) && dictCheck() != size){
    fprintf(stderr, "ERROR: wrong size after deletions\n");
    return 1;
  }

  PHASE("drain", n - half, {
      for(uint64_t i = half; i < n; i++) dictDelete(&K[i]);
      size = 0;
    });

  dictFinalize();
  return 0;
}
