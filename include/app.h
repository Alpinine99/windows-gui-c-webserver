#pragma once

#include <defs.h>
#include <windows.h>

#define FLAG_HELP "--help"
#define FLAG_PORT "--port"
#define FLAG_BIND "--bind"
#define FLAG_PATH "--dir"
#define FLAG_NAME "--name"

#define INFO_TAG		"[" NAME "/info]    "
#define DEBUG_TAG		"[" NAME "/debug]   "
#define ERROR_TAG		"[" NAME "/error]   "
#define WARNING_TAG	"[" NAME "/warning] "

typedef struct {
	int lastp_x, lastp_y, initial_w, initial_h;
} AppCache;

typedef WCHAR WINPATH[MAX_PATH];

typedef struct {
	HWND hwnd;
	unsigned short 	port;
	char* 	address;
	WINPATH path;
	char* 	serverName;
} config_t;

int startApp(HWND hwnd, void *arg);
void storeCache(AppCache *cache);
void loadCache(AppCache *cache);
void stopApp(void);

