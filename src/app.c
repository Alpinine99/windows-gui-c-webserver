#include <app.h>

unsigned __stdcall App(void *arg);
static volatile bool stopProcess = false;

int startApp(HWND hwnd, void *arg) {
	config_t *config = (config_t*)malloc(sizeof(config_t));
	if (!config) return 1;
	config->hwnd = hwnd;
	if (loadConfig(config) != 0) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to load config file, check and restart"));
		return 1;
	}

	char *arguments = (char*) arg;
#if NDEBUG != 1
	char *text = (char*) malloc(256);
	char *ts = timestamp();
	snprintf(text, 256, "%s " DEBUG_TAG "arguments=%s\r\n", ts, arguments);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)text);
	free(ts);
#endif

	// interpret arguments
	const char* sep = " ";
	char* tok = strtok(arguments, sep);
	int i=0;
	while (tok) {
		char status[256] = {0};
		if (strncmp(tok, FLAG_HELP, strlen(FLAG_HELP)) == 0) {
			// help command
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)helpPage());
			return 0;
		} else if (strncmp(tok, FLAG_PORT, strlen(FLAG_PORT)) == 0) {
			// get port
			char* port = strtok(NULL, sep);
			if (!port) {
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(FLAG_PORT ":- No port specified"));
				return 1;
			}
			config->port = atoi(port);
			if (config->port <= 0 || config->port > 65535) {
				snprintf(status, 256, FLAG_PORT ":- invalid port: '%d', port must be an integer in the range 1-65535", config->port);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, 256, "PORT=%d", config->port);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else if (strncmp(tok, FLAG_BIND, strlen(FLAG_BIND)) == 0) {
			// bind address
			char* addr = strtok(NULL, sep);
			if (!addr) {
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(FLAG_BIND ":- No bind address specified"));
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
				snprintf(status, 256, FLAG_BIND ":- invalid bind address: '%s', valid addresses (localhost,127.0.0.1,0.0.0.0)", addr);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, 256, "ADDRESS=%s", config->address);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else if (strncmp(tok, FLAG_PATH, strlen(FLAG_PATH)) == 0) {
			// handle path
			char* path = strtok(NULL, sep);
			if (!path) {
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(FLAG_PATH ":- No path specified"));
				return 1;
			}
			
			// cleanup quotes
			if ((path[0] == '"' && path[strlen(path)-1] == '"') || (path[0] == '\'' && path[strlen(path)-1] == '\'')) {
				path++;
				path[strlen(path)-1] = '\0';
			} 

			if (MultiByteToWideChar(
				CP_ACP, 0, path, -1,
				config->path, MAX_PATH
			) == 0) {
				snprintf(status, 256, FLAG_PATH ":- invalid path: %s, conversion failed", path);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}

			DWORD attrs = GetFileAttributesW(config->path);
			if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
				snprintf(status, 256, FLAG_PATH ":- invalid directory specified: '%s', use . for current directory", path);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, 256, "PATH=%s", path);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else if (strncmp(tok, FLAG_NAME, strlen(FLAG_NAME)) == 0) {
			// handle server name
			config->serverName = strtok(NULL, sep);
			if (!config->serverName) {
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(FLAG_NAME ":- No name specified"));
				return 1;
			}
			
			// cleanup quotes
			if ((config->serverName[0] == '"' && config->serverName[strlen(config->serverName)-1] == '"') || 
					(config->serverName[0] == '\'' && config->serverName[strlen(config->serverName)-1] == '\'')
				) {
				config->serverName++;
				config->serverName[strlen(config->serverName)-1] = '\0';
			}

			if (strlen(config->serverName) > MAX_SERVER_NAME_LEN) {
				snprintf(status, 256, FLAG_NAME ":- invalid server name: %s, server name maximum length is: %d", config->serverName, MAX_SERVER_NAME_LEN);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, 256, "SERVER_NAME=%s", config->serverName);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else {
			snprintf(status, 256, "%s:- unknown flag", tok);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
			return 1;
		}
		tok = strtok(NULL, sep);
	}

	uintptr_t hThread = _beginthreadex(
		NULL, 0, App, config, 0, NULL
	);

	if (hThread != 0) {
		CloseHandle((HANDLE) hThread);
	} else {
		// thread creation failed
		char* status = (char*) malloc(256);
		snprintf(status, 256, "failed to start app thread, code=%d", hThread);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
		free(config);
		return 1;
	}
	return 0;
}

unsigned __stdcall App(void *arg) {
	config_t *config = (config_t*) arg;
	char* s = (char*) malloc(1024);
	snprintf(s, 512, 
		"config = {\r\n"
		"  .port=%d,\r\n"
		"  .address=%s,\r\n"
		"  .path=%ls,\r\n"
		"  .name=%s\r\n"
		"}\r\n", config->port, config->address, config->path, config->serverName
	);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)s);

	int i = 1;
	while (!stopProcess) {
		Sleep(10000);
		char *msg = (char*) malloc(256);
		char *ts = timestamp();
		snprintf(msg, 256, "%s " INFO_TAG "new updates %d\r\n", ts, i++);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
		free(ts);
	}
	char *msg = (char*) malloc(256);
	snprintf(msg, 256, INFO_TAG "exiting as per user command ... \r\n");
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
	free(config);
	return 0;
}

void stopApp(void) {
	stopProcess = true;
}

