/* Adapters for the C++ baselines:
 *   -DDICT_STDSET  std::set (a red-black tree in libstdc++)
 *   -DDICT_TLX     tlx::btree_set (B+-tree of T. Bingmann, third_party/tlx)
 * Both use an allocator that goes through alloc.c, so that the memory is
 * accounted in the same way as for the C structures.
 */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <set>
#include <new>

extern "C" {
#include "dict.h"
#include "alloc.h"
}

template <class T> struct countingAllocator {
  typedef T value_type;
  countingAllocator() noexcept {}
  template <class U> countingAllocator(const countingAllocator<U> &) noexcept {}
  T *allocate(std::size_t n) {
    return static_cast<T *>(xmalloc(n * sizeof(T)));
  }
  void deallocate(T *p, std::size_t) noexcept { xfree(p); }
  template <class U> struct rebind { typedef countingAllocator<U> other; };
};
template <class T, class U>
bool operator==(const countingAllocator<T> &, const countingAllocator<U> &) { return true; }
template <class T, class U>
bool operator!=(const countingAllocator<T> &, const countingAllocator<U> &) { return false; }

struct keyLess {
  bool operator()(const struct key &a, const struct key &b) const {
    return Ecmp(&a, &b) < 0;
  }
};

#if defined(DICT_STDSET)
typedef std::set<struct key, keyLess, countingAllocator<struct key> > setT;
extern "C" { const char *dictName = "std::set"; }
/* Node of the libstdc++ red-black tree: color, parent, left, right */
static const std::size_t nodeOvh = 4 * sizeof(void *);
#elif defined(DICT_TLX)
#include <tlx/container/btree_set.hpp>
typedef tlx::btree_set<struct key, keyLess,
                       tlx::btree_default_traits<struct key, struct key>,
                       countingAllocator<struct key> > setT;
extern "C" { const char *dictName = "tlx::btree"; }
#else
#error "Define DICT_STDSET or DICT_TLX"
#endif

static setT *S = nullptr;

extern "C" {

void dictInit(uint32_t) { S = new setT(); }
bool dictFind(struct key *f) { return S->find(*f) != S->end(); }
void dictInsert(struct key *f) { S->insert(*f); }
void dictDelete(struct key *f) { S->erase(*f); }
void dictFinalize(void) { delete S; S = nullptr; }

uint64_t dictCheck(void)
{
  uint64_t c = 0;
  const struct key *p = nullptr;
  for(const struct key &k : *S){
    if(p != nullptr && 0 <= Ecmp(p, &k)) return UINT64_MAX;
    p = &k;
    c++;
  }
  return c;
}

void dictSpace(struct dictSpace *s)
{
  s->keyBytes = S->size() * sizeof(struct key);
#if defined(DICT_STDSET)
  s->ovhBytes = S->size() * nodeOvh;
#else
  /* Everything that the B+-tree allocated that is not a key */
  int64_t held = memStats.usable;
  s->ovhBytes = held > (int64_t)s->keyBytes ? held - s->keyBytes : 0;
#endif
  s->poolBytes = 0;
}

bool dictParam(const char *, double) { return false; }

}
