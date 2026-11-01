/* Adapter for the plain splay tree (splay.c), a pointer based baseline */
#include "dict.h"
#include "splay.h"

const char *dictName = "Splay";

static splayNode root = NULL;

void dictInit(uint32_t nmax) { splayInitialize(nmax); }
bool dictFind(key f) { return splayFind(f, &root); }
void dictInsert(key f) { splayInsert(f, &root); }
void dictDelete(key f) { splayDelete(f, &root); }

void dictFinalize(void)
{
  splayClear(&root);
  splayFinalize();
}

uint64_t dictCheck(void) { return splayCheck(root); }

void dictSpace(struct dictSpace *s)
{
  s->keyBytes = splayLive() * sizeof(struct key);
  s->ovhBytes = splayLive() * (splayNodeSize() - sizeof(struct key));
  s->poolBytes = splayPoolBytes();
}

bool dictParam(const char *name, double value)
{
  (void)name; (void)value;
  return false;
}
