#include <windows.h>
#include <process.h>
#include <app.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define TAG "[app/main] "

typedef struct {
	HWND hwnd;
	int argc;
	char argv[];
} ThreadParams_t;

unsigned __stdcall App(void *arg);
static volatile bool stopProcess = false;


int startApp(HWND hwnd, void *arg) {
	ThreadParams_t *params = (ThreadParams_t*)malloc(sizeof(ThreadParams_t));
	if (!params) return 1;
	params->hwnd = hwnd;

	char *a = (char*) arg;
	char *arguments = (char*) malloc(128);
	snprintf(arguments, 128, TAG "arguments=%s\r\n", a);
	PostMessageA(params->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)arguments);

	uintptr_t hThread = _beginthreadex(
		NULL, 0, App, params, 0, NULL
	);

	if (hThread != 0) {
		CloseHandle((HANDLE) hThread);
	} else {
		// thread creation failed
		free(params);
		return 1;
	}
	return 0;
}

void stopApp() {
	stopProcess = true;
}

unsigned __stdcall App(void *arg) {
	ThreadParams_t *params = (ThreadParams_t*) arg;
	int i = 1;
	while (!stopProcess) {
		Sleep(1000);
		char *msg = (char*) malloc(128);
		snprintf(msg, 128, TAG "new updates %d\r\n", i++);
		PostMessageA(params->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
	}
	char *msg = (char*) malloc(128);
	snprintf(msg, 128, TAG "exiting as per user command ... \r\n");
	PostMessageA(params->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
	free(params);
	return 0;
}

void loadCache(AppCache *cache) {
	FILE *file = fopen(CACHEFILE, "rb");
	if (!file) {
		cache->initial_w = WIN_WIDTH;
		cache->initial_h = WIN_HEIGHT;
		cache->lastp_x = inititial_pos_x;
		cache->lastp_y = inititial_pos_y;
		storeCache(cache);
		return;
	}
	fread(cache, 1, sizeof(AppCache), file);
	fclose(file);
}

void storeCache(AppCache *cache) {
	FILE *file = fopen(CACHEFILE, "wb");
	if (!file) return;
	fwrite(cache, 1, sizeof(AppCache), file);
	fclose(file);
}

