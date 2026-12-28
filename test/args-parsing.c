#include <stdio.h>
#include <stdlib.h>


int main(void) {
  /*
   *  __argc (int)
   *   __argv (char*[])
   *   Are macros handled by windows via stdlib
   */
  for (int i=0; i<__argc; i++)
    printf("__argv[%d]=%s\n", i, __argv[i]);

  return 0;
}
