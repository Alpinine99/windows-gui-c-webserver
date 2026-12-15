#pragma once

#include <winsock2.h>
#include <ws2tcpip.h>

#include <windows.h>
#include <process.h>

// common across app.c and cache-config.c
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

// common definitions
#include <defs.h>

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

// app.c
int startApp(HWND hwnd, void *arg);
void stopApp(void);

// cache-config.c
int loadConfig(config_t* config);
int generateConfig(config_t* config);
void storeCache(AppCache *cache);
void loadCache(AppCache *cache);

// formatter.c
char* timestamp(void);
char* helpPage(void);
char* runtimeError(char* context);
char* logInfo(char* context);
char* logWarning(char* context);
char* error(char* context);
char* configSuccessful(char* context);

