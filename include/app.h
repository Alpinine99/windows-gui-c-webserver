#pragma once

#include <defs.h>
#include <windows.h>


typedef struct {
	int lastp_x, lastp_y, initial_w, initial_h;
} AppCache;

int startApp(HWND hwnd, void *arg);
void storeCache(AppCache *cache);
void loadCache(AppCache *cache);
void stopApp(void);

