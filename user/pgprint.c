#include "kernel/types.h"
#include "user/user.h"

// usage: pgprint program [args...]
// Runs program like the shell does, but the kernel prints the page table
// of program at the end of exec(). Without pgprint, exec prints nothing.
int
main(int argc, char *argv[])
{
  if(argc < 2){
    fprintf(2, "usage: pgprint program [args...]\n");
    exit(1);
  }
  pgprint(1);
  exec(argv[1], &argv[1]);
  fprintf(2, "pgprint: exec %s failed\n", argv[1]);
  exit(1);
}
