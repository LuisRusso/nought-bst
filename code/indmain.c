/*
 * Command line driver of the indirection tree. Same commands as clrsmain.c,
 * except R; the parameters can be given as arguments: indirection t=4 alpha=0.25
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "key.h"
#include "indirection.h"

int
main(int argc, char *argv[])
{
  for(int a = 1; a < argc; a++){
    double v;
    if(1 == sscanf(argv[a], "t=%lf", &v)) indThreshold = (uint32_t)v;
    else if(1 == sscanf(argv[a], "alpha=%lf", &v)) indAlpha = v;
    else { fprintf(stderr, "Unknown argument %s\n", argv[a]); return 2; }
  }

  initializePool(1u << 20);
  subTree root = subTreeAlloc();

  struct key f;
  int c;
  FILE *out = stdout;

  while(true){
    c = getchar();

    switch(c){
    case 'Q': /* Query */
      if(keyScan(stdin, &f)){
        keyPrint(out, &f);
        fprintf(out, findF(&f, root) ? " found\n" : " absent\n");
      }
      break;

    case 'I':
      if(keyScan(stdin, &f)) insertF(&f, root);
      break;

    case 'D':
      if(keyScan(stdin, &f)) deleteF(&f, root);
      break;

    case 'P':
      cliPrintStruct(root);
      break;

    case 'S':
      generateTikz(out, root);
      break;

    case 'C':
      fprintf(out, "check ok, %u elements\n", indirectionCheck(root));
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
  subTreeFree(root);
  freePool();

  return 0;
}
