#include <stdio.h>
#include <string.h>
#include <windows.h>


char *resolveRoute(const char* route);

int main(void) {
  const char *route = "/uploads/../site-1/index.html";
  char *resolved = resolveRoute(route);
  printf("resolved=%s, route=%s\n", resolved, route);
  free(resolved);

  return 0;
}

char *resolveRoute(const char* route) {
	char pwd[MAX_PATH] = {0}, routedir[MAX_PATH] = {0};
	// ensure route starts with '/'
	if (!route || route[0] != '/') return NULL;
	// reject alternative data stream "/index.html::$DATA"
	if (strchr(route, ':') != NULL) return NULL;

	// absolute path
	if (_fullpath(pwd, ".", MAX_PATH) == NULL) return NULL;
	// remove trailing '\\'
	size_t rootLen = strlen(pwd);
	if (rootLen > 3 && pwd[rootLen-1] == '\\') {
		pwd[rootLen-1] = '\0'; rootLen--;
	}

	// resolve ../ and ./
	if (_fullpath(routedir, route+1, MAX_PATH) == NULL) return NULL;
	// check file in safe root path caseinsitive
	if (_strnicmp(pwd, routedir, rootLen) != 0) return NULL;
	// prevent sibling-directory bypass "C:\www" and target is "C:\www-secret"
	if (routedir[rootLen] != '\0' && routedir[rootLen] != '\\') return NULL;

  // minus pwd
  char *relroute = strdup(routedir+rootLen);

  // replace '\\' with '/'
  char *bslash = strchr(relroute, '\\');
  while (bslash) {
    bslash[0] = '/';
    bslash = strchr(relroute, '\\');
  }

	return relroute;
}
