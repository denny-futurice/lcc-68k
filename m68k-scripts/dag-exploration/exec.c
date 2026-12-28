#include <stdio.h>

int main(int argc, char *argv []) {
  int idx = 0;
  printf(
	 "argc: %i\n",
	  argc);

  while (idx < argc) {
    printf("argv[%i] -> %s\n", idx, argv [idx]);
    idx++;
  }
  return 0;
}
