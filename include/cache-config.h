#pragma once


typedef struct {
	int lastp_x, lastp_y, initial_w, initial_h;
} AppCache;

typedef struct {
	HWND hwnd;
	unsigned short 	port;
	char* 	address;
	char* path;
	char* 	serverName;
} config_t;

// cache-config.c
int loadConfig(config_t* config);
int generateConfig(config_t* config);
void storeCache(AppCache *cache);
void loadCache(AppCache *cache);
