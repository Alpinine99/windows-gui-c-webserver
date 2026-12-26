#pragma once

#include <stdint.h>


typedef struct {
	int lastp_x, lastp_y, initial_w, initial_h;
} AppCache;

typedef struct {
	HWND hwnd;
	unsigned short port;
	char*	address;
	char*	path;
	char*	serverName;
	char* uploadRoutes;
	uint64_t maxUploadSize;
  DWORD timeout_s;
	LONG maxThreads;
} config_t;

// cache-config.c
int unQuote(char** sp);
int loadConfig(config_t* config);
int generateConfig(config_t* config);
void storeCache(const AppCache *cache);
void loadCache(AppCache *cache);
int parseU64(const char *str, uint64_t *out);
