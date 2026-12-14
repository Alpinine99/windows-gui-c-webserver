#include <windows.h>
#include <process.h>
#include <app.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>

unsigned __stdcall App(void *arg);
char* helpPage(void);
char* error(char* context);
char* configSuccessful(char* context);
int loadConfig(config_t* config);
int generateConfig(config_t* config);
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
	snprintf(text, 256, DEBUG_TAG "arguments=%s\r\n", arguments);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)text);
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
		free(config);
		return 1;
	}
	return 0;
}

void stopApp(void) {
	stopProcess = true;
}

char* error(char* context) {
	char* s = (char*) malloc(256 + 128);
	snprintf(s, 256 + 128, ERROR_TAG "ERROR: %s, use " FLAG_HELP " flag for help\r\n", context);
	return s;
}

char* configSuccessful(char* context) {
	char* s = (char*) malloc(256 + 128);
	snprintf(s, 256 + 128, INFO_TAG "config loaded %s\r\n", context);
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
		"  " FLAG_HELP "                           # print help\r\n"
		"  " FLAG_PORT " <port>                    # passing the server port\r\n"
		"  " FLAG_BIND " <127.0.0.1|0.0.0.0>       # binding address\r\n"
		"  " FLAG_PATH " \"C:\\\\path\\to\\files\"         # web files root\r\n"
		"  " FLAG_NAME " \"server name\"             # set server name of maximum length: %d\r\n", MAX_SERVER_NAME_LEN
	);
	return help;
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
		snprintf(msg, 256, INFO_TAG "new updates %d\r\n", i++);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
	}
	char *msg = (char*) malloc(256);
	snprintf(msg, 256, INFO_TAG "exiting as per user command ... \r\n");
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)msg);
	free(config);
	return 0;
}

int loadConfig(config_t* config) {
	FILE *file = fopen(CONFIGFILE, "r");
	if (!file) {
		return generateConfig(config);
	}
	int lineNo = 0;
	char _line[1024] = {0};
	while (fgets(_line, sizeof(_line), file) != NULL) {
		lineNo++;
		char *line = _line;
		line[strlen(line)-1] = '\0';
#if NDEBUG != 1
		char *s = (char*) malloc(1024 + 256);
		snprintf(s, 1024 + 128, DEBUG_TAG CONFIGFILE "[%d]:- config line: '%s'\r\n", lineNo, line);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)s);
#endif

		int len = strlen(line);
		for (int i=0; i<len; i++) {
			if (!isspace((unsigned char)line[0]) || line[0] == EOF) break;
			line++;
		}
		if (strlen(line) <= 0 || line[0] == '#') continue;

		//interpret config
		char* status = (char*) malloc(256);
		if (strncmp(line, KEY_PORT, strlen(KEY_PORT)) == 0) {
			char* port = line + strlen(KEY_PORT);
			if (!port) {
				snprintf(status, 256, CONFIGFILE "[%d]:- No port specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			config->port = atoi(port);
			if (config->port <= 0 || config->port > 65535) {
				snprintf(status, 256, CONFIGFILE "[%d]:- invalid port: '%d', port must be an integer in the range 1-65535", lineNo, config->port);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else if (strncmp(line, KEY_BIND_ADDRESS, strlen(KEY_BIND_ADDRESS)) == 0) {
			char* addr = line + strlen(KEY_BIND_ADDRESS);
			if (!addr) {
				snprintf(status, 256, CONFIGFILE "[%d]:- No bind address specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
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
				snprintf(status, 256, CONFIGFILE "[%d]:- invalid bind address: '%s', valid addresses (localhost,127.0.0.1,0.0.0.0)", lineNo, addr);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else if (strncmp(line, KEY_PATH, strlen(KEY_PATH)) == 0) {
			char* path = line + strlen(KEY_PATH);
			if (!path) {
				snprintf(status, 256, CONFIGFILE "[%d]:- No path specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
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
				snprintf(status, 256, CONFIGFILE "[%d]:- invalid path: %s, conversion failed", lineNo, path);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}

			DWORD attrs = GetFileAttributesW(config->path);
			if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
				snprintf(status, 256, CONFIGFILE "[%d]:- invalid directory specified: '%s', use . for current directory", lineNo, path);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else if (strncmp(line, KEY_SERVER_NAME, strlen(KEY_SERVER_NAME)) == 0) {
			config->serverName = strdup(line + strlen(KEY_SERVER_NAME));
			if (!config->serverName) {
				snprintf(status, 256, CONFIGFILE "[%d]:- No name specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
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
				snprintf(status, 256, CONFIGFILE "[%d]:- invalid server name: %s, server name maximum length is: %d",
					lineNo, config->serverName, MAX_SERVER_NAME_LEN
				);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else {
			snprintf(status, 256, CONFIGFILE "[%d]:- '%s' unknown config", lineNo, line);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
			return 1;
		}
	}
	fclose(file);
	return 0;
}

int generateConfig(config_t* config) {
	FILE *file = fopen(CONFIGFILE, "w");
	if (!file) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to open config file for writing"));
		return 1;
	}

	char conf[1024] = {0};
	snprintf(conf, 1024, 
		"# This is a config autogenerated by '" NAME "' web server application\n"
		"# Thanks for using " NAME " please do leave a feed back to help on improvements\n"
		"# \n"
		"# NOTE: the only acceptable format is KEY=VALUE and or KEY=\"VALUE\" for path,bind and name\n"
		"\n"
		KEY_PORT					"%d\n"
		KEY_BIND_ADDRESS	"\"" DEFAULT_BIND_ADDRESS	"\"\n"
		KEY_PATH					"\"" DEFAULT_SERVE_PATH		"\"\n"
		KEY_SERVER_NAME		"\"" DEFAULT_SERVER_NAME	"\"\n"
		"\n", DEFAULT_PORT
	);
	fwrite(conf, 1, strlen(conf), file);
	fclose(file);

	config->port = DEFAULT_PORT;
	config->address = DEFAULT_BIND_ADDRESS;
	config->serverName = DEFAULT_SERVER_NAME;

	if (MultiByteToWideChar(
		CP_ACP, 0, DEFAULT_SERVE_PATH, -1,
		config->path, MAX_PATH
	) == 0) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to convert DEFAULT_SERVE_PATH to wchar"));
		return 1;
	}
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

