/* Adapter for the 0BST (clrs.c), or the hybrid 0BST with -DHYBRID */
#include <string.h>
#include "dict.h"
#include "clrs.h"
#ifdef HYBRID
#include "splay.h"
#endif

#ifdef HYBRID
const char *dictName = "H0BST";
#else
const char *dictName = "0BST";
#endif

void dictInit(uint32_t nmax) { clrsInitialize(nmax); }
bool dictFind(key f) { return findF(f); }
void dictInsert(key f) { insertF(f); }
void dictDelete(key f) { deleteF(f); }
void dictFinalize(void) { clrsFinalize(); }
uint64_t dictCheck(void) { return clrsCheck(); }

void dictSpace(struct dictSpace *s)
{
  struct clrsStats st;
  clrsStats(&st);
  s->keyBytes = st.keyBytes + st.bstNodes * sizeof(struct key);
  /* struct markedArray, plus the pointer in Ai, per level */
  s->ovhBytes = st.arrays * (sizeof(void *) + sizeof(uint32_t))
              + st.levels * sizeof(void *)
              + (st.bstBytes - st.bstNodes * sizeof(struct key));
#ifdef HYBRID
  s->poolBytes = splayPoolBytes();
#else
  s->poolBytes = 0;
#endif
}

bool dictParam(const char *name, double value)
{
  if(0 == strcmp(name, "r")){ purgeRatio = value; return true; }
#ifdef HYBRID
  if(0 == strcmp(name, "c")){ hybridC = value; return true; }
#endif
  return false;
}
