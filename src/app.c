#include <windows.h>
#include <process.h>
#include <app.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define TAG "[app/main] "

typedef WCHAR WINPATH[MAX_PATH];

typedef struct {
	HWND hwnd;
	unsigned short 	port;	// --port <port>
	char* 	address;			// --bind <127.0.0.1|0.0.0.0>
	WINPATH path;					// --serve "C:\\path\\to\\files" 
	char* 	serverName;		// --name "server name"
} config_t;

unsigned __stdcall App(void *arg);
char* helpPage(void);
char* error(char* context);
char* configSuccessful(char* context);
static volatile bool stopProcess = false;

int startApp(HWND hwnd, void *arg) {
	config_t *config = (config_t*)malloc(sizeof(config_t));
	if (!config) return 1;
	config->hwnd = hwnd;

	char *arguments = (char*) arg;
	char *text = (char*) malloc(128);
	snprintf(text, 128, TAG "arguments=%s\r\n", arguments);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)text);

	// interpret arguments
	const char* sep = " ";
	char* tok = strtok(arguments, sep);
	int i=0;
	while (tok) {
		char status[128] = {0};
		if (strncmp(tok, "--help", strlen("--help")) == 0) {
			// help command
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)helpPage());
			return 0;
		} else if (strncmp(tok, "--port", strlen("--port")) == 0) {
			// get port
			char* port = strtok(NULL, sep);
			if (!port) {
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("No port specified"));
				return 1;
			}
			config->port = atoi(port);
			if (config->port <= 0 || config->port > 65535) {
				snprintf(status, 128, "invalid port: '%d', port must be an integer in the range 1-65535", config->port);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, 128, "PORT=%d", config->port);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else if (strncmp(tok, "--bind", strlen("--bind")) == 0) {
			// bind address
			char* addr = strtok(NULL, sep);
			if (!addr) {
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("No bind address specified"));
				return 1;
			}
			// cleanup quotes
			if ((addr[0] == '"' && addr[strlen(addr)-1] == '"') || (addr[0] == '\'' && addr[strlen(addr)-1] == '\'')) {
				addr++;
				addr[strlen(addr)-1] = '\0';
			} 
			if (strncmp(addr, "127.0.0.1", strlen("127.0.0.1")) == 0 || strncmp(addr, "localhost", strlen("localhost")) == 0) {
				config->address = "127.0.0.1";
			} else if (strncmp(addr, "0.0.0.0", strlen("0.0.0.0")) == 0) { 
				config->address = "0.0.0.0";
			} else {
				snprintf(status, 128, "invalid bind address: '%s', valid addresses (localhost,127.0.0.1,0.0.0.0)", addr);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, 128, "ADDRESS=%s", config->address);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		}
		text = (char*) malloc(128);
		snprintf(text, 128, TAG "argument%d=%s\r\n", i++, tok);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)text);
		tok = strtok(NULL, sep);
	}

	uintptr_t hThread = _beginthreadex(
		NULL, 0, App, config, 0, NULL
	);

	if (hThread != 0) {
		CloseHandle((HANDLE) hThread);
	} else {
		// thread creation failed
		free(config);
		return 1;
	}
	return 0;
}

void stopApp(void) {
	stopProcess = true;
}

char* error(char* context) {
	char* s = (char*) malloc(256);
	snprintf(s, 256, TAG "ERROR: %s, use --help flag for help\r\n", context);
	return s;
}

char* configSuccessful(char* context) {
	char* s = (char*) malloc(256);
	snprintf(s, 256, TAG "config loaded %s\r\n", context);
	return s;
}

char* helpPage(void) {
	char* help = (char*) malloc(1024);

	snprintf(help, 1024,	
		"USAGE:\r\n"
		"  " NAME " [OPTIONS]\r\n"
		"DESCRIPTION:\r\n"
		"  This is a simple implementation of a windows web server\r\n"
		"OPTIONS:\r\n"
		"  --help                           # print help\r\n"
		"  --port <port>                    # passing the server port\r\n"
		"  --bind <127.0.0.1|0.0.0.0>       # binding address\r\n"
		"  --serve \"C:\\path\\to\\files\"       # web files root\r\n"
		"  --name \"server name\"             # set server name\r\n"
	);
	return help;
}

unsigned __stdcall App(void *arg) {
	config_t *config = (config_t*) arg;
	int i = 1;
	while (!stopProcess) {
		Sleep(1000);
		char *msg = (char*) malloc(128);
		snprintf(msg, 128, TAG "new updates %d\r\n", i++);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
	}
	char *msg = (char*) malloc(128);
	snprintf(msg, 128, TAG "exiting as per user command ... \r\n");
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
	free(config);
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

