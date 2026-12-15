#include <app.h>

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
		char *ts = timestamp();
		char *s = (char*) malloc(1024 + 256);
		snprintf(s, 1024 + 128, "%s " DEBUG_TAG CONFIGFILE "[%d]:- config line: '%s'\r\n", ts, lineNo, line);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)s);
		free(ts);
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

