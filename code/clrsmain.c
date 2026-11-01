/*
 * Command line driver of the 0BST (and of the hybrid 0BST, -DHYBRID).
 * Reads commands from stdin, one per line:
 *   I k   insert k          D k   delete k        Q k   query k
 *   P     print structure   S     print TikZ      C     check invariants
 *   F f   redirect output to file f               U     undo redirection
 *   R r   set the purge ratio                     # ... comment
 *   X     exit
 * Keys are written as num/denum for fractions and as integers otherwise.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#include "key.h"
#include "clrs.h"

int
main(void)
{
  struct key f;
  int c;
  FILE *out = stdout;
  double r;

  clrsInitialize(1u << 20);

  while(true){
    c = getchar();

    switch(c){
    case 'I':
      if(keyScan(stdin, &f)) insertF(&f);
      break;

    case 'D':
      if(keyScan(stdin, &f)) deleteF(&f);
      break;

    case 'Q':
      if(keyScan(stdin, &f)){
        keyPrint(out, &f);
        fprintf(out, findF(&f) ? " found\n" : " absent\n");
      }
      break;

    case 'R':
      if(1 == scanf("%lf", &r)) purgeRatio = r;
      break;

    case 'P':
      printStruct(out);
      fputc('\n', out);
      break;

    case 'S':
      tikzStruct(out);
      break;

    case 'C':
      fprintf(out, "check ok, %llu active\n", (unsigned long long)clrsCheck());
      break;

    case 'F': {
      char fname[128];
      if(1 == scanf("%127s", fname)){
        out = fopen(fname, "w");
        if(NULL == out){ perror(fname); return 1; }
      }
      break;
    }

    case 'U': /* Undo file */
      if(stdout != out) fclose(out);
      out = stdout;
      break;

    case '\n':
      continue;

    case '#': /* Comment */
      break;

    default: case 'X': case EOF:
      goto finishup;
    }

    do c = getchar();
    while('\n' != c && EOF != c);
  }

 finishup:
  if(stdout != out) fclose(out);
  clrsFinalize();

  return 0;
}
