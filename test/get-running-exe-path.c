#include <stdio.h>
#include <windows.h>


int main(void) {
  char path[MAX_PATH] = {0};

  DWORD len = GetModuleFileNameA(NULL, path, sizeof(path));

  printf("path=%s\n", path);
  return 0;
}
