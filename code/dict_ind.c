/* Adapter for the indirection tree (indirection.c) */
#include <string.h>
#include <math.h>
#include "dict.h"
#include "alloc.h"
#include "indirection.h"

const char *dictName = "IT";

static subTree root = NULL;

/* Calibrated alpha of indirectionConsts.bc: the root of
   ln(2n/t)/H(alpha) = t, where H is the binary entropy in nats, found by
   bisection in [0.05, 0.40]. The result is limited so that a perfectly
   balanced node of size t is balanced. */
static double fcal(double a, double n, double t)
{
  double h = -a*log(a) - (1-a)*log(1-a);
  return log(2*n/t)/h - t;
}

static double calibrateAlpha(double n, double t)
{
  double lo = 0.05, hi = 0.40;
  while(hi - lo > 1e-6){
    double mid = (lo + hi)/2;
    if(fcal(lo, n, t)*fcal(mid, n, t) < 0) hi = mid;
    else lo = mid;
  }
  double amax = (1.0 - 2.0/t)/2.0 - 1e-9;
  return lo < amax ? lo : amax;
}

void dictInit(uint32_t nmax)
{
  if(indAlpha <= 0) indAlpha = calibrateAlpha(nmax, indThreshold);
  initializePool(nmax);
  root = subTreeAlloc();
}

bool dictFind(key f) { return NULL != findF(f, root); }
void dictInsert(key f) { insertF(f, root); }
void dictDelete(key f) { deleteF(f, root); }

void dictFinalize(void)
{
  subTreeFree(root);
  root = NULL;
  freePool();
}

uint64_t dictCheck(void) { return indirectionCheck(root); }

void dictSpace(struct dictSpace *s)
{
  struct indStats st;
  indirectionStats(root, &st);
  s->keyBytes = st.keyBytes;
  s->ovhBytes = st.ptrBytes + 8; /* nodes' subTree fields, plus the root */
  s->poolBytes = indPoolBytes();
}

bool dictParam(const char *name, double value)
{
  if(0 == strcmp(name, "t")){ indThreshold = (uint32_t)value; return true; }
  if(0 == strcmp(name, "alpha")){ indAlpha = value; return true; }
  return false;
}
