#ifndef _DICT_H
#define _DICT_H

/*
 * Common interface used by the tests and the benchmarks. Every data
 * structure (ours and the baselines) provides one adapter that implements
 * these functions, and each program is linked with exactly one adapter.
 */

#include <stdint.h>
#include <stdbool.h>
#include "key.h"

#ifdef __cplusplus
extern "C" {
#endif

struct dictSpace {
  uint64_t keyBytes;   /* bytes used to store keys (active, marked, copies) */
  uint64_t ovhBytes;   /* bytes of pointers, counters and other fields */
  uint64_t poolBytes;  /* bytes of node pools in use (not malloc'ed) */
};

extern const char *dictName;

void dictInit(uint32_t nmax);
bool dictFind(struct key *f);
void dictInsert(struct key *f);
void dictDelete(struct key *f);
void dictFinalize(void);
/* Checks the invariants of the structure, returns its size */
uint64_t dictCheck(void);
/* Bytes that the structure itself accounts for, excluding the allocator */
void dictSpace(struct dictSpace *s);
/* Parameters given on the command line as name=value, returns false if
   the name is unknown */
bool dictParam(const char *name, double value);

#ifdef __cplusplus
}
#endif

#endif /* _DICT_H */
