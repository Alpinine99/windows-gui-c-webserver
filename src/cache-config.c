#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <ctype.h>
#include <errno.h>

#include <windows.h>

#include <defs.h>
#include <formatter.h>
#include <cache-config.h>


static int parseUploadSize(const char* s, uint64_t *out);
static int unQuote(const config_t* config, int lineNo, char** sp);

int loadConfig(config_t* config) {
	FILE *file = fopen(CONFIGFILE, "r");
	if (!file) return generateConfig(config);

	int lineNo = 0;
	char _line[1024] = {0};
	while (fgets(_line, sizeof(_line), file) != NULL) {
		lineNo++;
		char *line = _line;
		line[strlen(line)-1] = '\0';
#if NDEBUG != 1
		char *ts = timestamp();
		char *s = (char*) malloc(1024 + 256);
		snprintf(s, 1024 + 255, "%s " DEBUG_TAG CONFIGFILE "[%d]:- config line: '%s'\r\n", ts, lineNo, line);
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
		char status[512] = {0};
		if (strncmp(line, KEY_PORT, strlen(KEY_PORT)) == 0) {
			char* port = line + strlen(KEY_PORT);
			if (!port) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No port specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			config->port = atoi(port);
			if (config->port <= 0 || config->port >= 65535) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid port: '%d', port must be an integer in the range 1-65535", lineNo, config->port);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else if (strncmp(line, KEY_BIND_ADDRESS, strlen(KEY_BIND_ADDRESS)) == 0) {
			char* addr = line + strlen(KEY_BIND_ADDRESS);
			if (!addr || strlen(addr) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No bind address specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			if (unQuote(config, lineNo, &addr) != 0) return 1;

			if (strncmp(addr, "127.0.0.1", strlen("127.0.0.1")) == 0 || strncmp(addr, "localhost", strlen("localhost")) == 0) {
				config->address = "127.0.0.1";
			} else if (strncmp(addr, "0.0.0.0", strlen("0.0.0.0")) == 0) { 
				config->address = "0.0.0.0";
			} else {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid bind address: '%s', use (localhost|127.0.0.1|0.0.0.0)", lineNo, addr);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else if (strncmp(line, KEY_PATH, strlen(KEY_PATH)) == 0) {
			char* path = line + strlen(KEY_PATH);
			if (!path || strlen(path) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No path specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			if (unQuote(config, lineNo, &path) != 0) return 1;

			struct _stat64 st;
			if (_stat64(path, &st) != 0 || !(st.st_mode & _S_IFDIR)) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid directory specified: '%s', use . for current directory", lineNo, path);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			config->path = strdup(path);
		} else if (strncmp(line, KEY_SERVER_NAME, strlen(KEY_SERVER_NAME)) == 0) {
			config->serverName = strdup(line + strlen(KEY_SERVER_NAME));
			if (!config->serverName || strlen(config->serverName) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No name specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			if (unQuote(config, lineNo, &config->serverName) != 0) return 1;

			if (strlen(config->serverName) > MAX_SERVER_NAME_LEN) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid server name: %s, server name maximum length is: %d",
					lineNo, config->serverName, MAX_SERVER_NAME_LEN
				);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else if (strncmp(line, KEY_MAX_UPLOAD_SIZE, strlen(KEY_MAX_UPLOAD_SIZE)) == 0) {
			char *fsize = line+strlen(KEY_MAX_UPLOAD_SIZE);
			if (!fsize || strlen(fsize) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No upload size specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			if (unQuote(config, lineNo, &fsize) != 0) return 1;

			if (parseUploadSize(fsize, &config->maxUploadSize) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' invalid size specified, use suffix (K|M|G) else bytes", lineNo, fsize);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
		} else if (strncmp(line, KEY_UPLOAD_ROUTES, strlen(KEY_UPLOAD_ROUTES)) == 0) {
			char* routes = line + strlen(KEY_UPLOAD_ROUTES);
			if (!routes || strlen(routes) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No upload routes specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			if (unQuote(config, lineNo, &routes) != 0) return 1;

			int err = 0;
			if (routes[0] != '/') err = 1;
			else {
				char *cur = strchr(routes+1, '/');
				while (cur) {
					if (cur[-1] != ',') { err = 1; break; }
					cur = strchr(cur+1, '/');
				}
			}
			if (err != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' ensure all uploads routes contain only one / at the start", lineNo, routes);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
      if (routes[strlen(routes)-1] == ',') routes[strlen(routes)-1] = '\0';
			config->uploadRoutes = strdup(routes);
		} else if (strncmp(line, KEY_MAX_THREADS, strlen(KEY_MAX_THREADS)) == 0) {
			char *maxTStr = line + strlen(KEY_MAX_THREADS);
			if (!maxTStr || strlen(maxTStr) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No thread count specified", lineNo);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			uint64_t maxThreads;
			if (parseU64(maxTStr, &maxThreads) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' invalid thread count specified", lineNo, maxTStr);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			if (maxThreads < 1 || maxThreads > MAX_THREAD_COUNT) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' thread count must be in the range 1-%d", lineNo, maxTStr, MAX_THREAD_COUNT);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			config->maxThreads = (LONG) maxThreads;
		} else {
			snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%.400s' unknown config", lineNo, line);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
			return 1;
		}
	}
	fclose(file);
	return 0;
}

static int unQuote(const config_t* config, int lineNo, char** sp) {
	char *s = *sp;
	size_t len = strlen(s);
	// cleanup quotes
	if (len >= 2 && ((s[0] == '"' && s[len-1] == '"') ||	(s[0] == '\'' && s[len-1] == '\''))) {
		s[len-1] = '\0';
		*sp = s + 1;
		s = *sp;
		len = strlen(s);
	}

	if (len >= 2 && (s[0] == '"' || s[len-1] == '"' ||	s[0] == '\'' || s[len-1] == '\'')) {
		char status[128] = {0};
		snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%.40s' unterminated quote", lineNo, s);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
		return 1;
	}
	return 0; 
}

int generateConfig(config_t* config) {
	FILE *file = fopen(CONFIGFILE, "w");
	if (!file) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to open config file for writing"));
		return 1;
	}

	char conf[2048] = {0};
	snprintf(conf, sizeof(conf), 
		"# This is a config autogenerated by '" NAME "' web server application\n"
		"# Thanks for using " NAME " please do leave a feed back to help on improvements\n"
		"# [Documentation] https://github.com/Alpinine99/windows-gui-c-webserver\n"
		"# [Core Author] Alpinine99\n"
		"# \n"
		"# NOTE: the only acceptable format is KEY=VALUE and or KEY=\"VALUE\" for string values\n"
		"\n"
		"\n"
		"# The port is expected as a integer between 1-65535\n"
		KEY_PORT							"%d\n"
		"\n"
		"# Bind addreses:\n"
		"#   localhost,127.0.0.1 only you computer\n"
		"#   0.0.0.0 your entire subnet if on a wifi connection accessible via your client ip e.g 192.168.10.4\n"
		KEY_BIND_ADDRESS			"\"" DEFAULT_BIND_ADDRESS			"\"\n"
		"\n"
		"# Server treats this as the root for your site it needs an index.html\n"
		"# Every subfolder in this needs an index.html too\n"
		KEY_PATH							"\"" DEFAULT_SERVE_PATH				"\"\n"
		"\n"
		"# This is the server name attatched to every response\n"
		KEY_SERVER_NAME				"\"" DEFAULT_SERVER_NAME			"\"\n"
		"\n"
		"# Sizes go by 1000 -> 1000bytes, 10K -> 10Kb, 10M -> 10Mb, 1G -> 1Gb\n"
		"# Files above this will be rejected for uploads, and must be integer no floats\n"
		KEY_MAX_UPLOAD_SIZE		"\""	 DEFAULT_MAX_UPLOAD_SIZE	"\"\n"
		"\n"
		"# Uploads routes are comma separated e.g \"/media,/uploads\"\n"
		"# These translates to paths relatice to website root\n"
		KEY_UPLOAD_ROUTES			"\"" DEFAULT_UPLOAD_ROUTES			"\"\n"
		"\n"
		"# Number on concurrent threads allowed\n"
		KEY_MAX_THREADS				"%d\n"
		"\n", DEFAULT_PORT, DEFAULT_MAX_THREADS
	);
	fwrite(conf, 1, strlen(conf), file);
	fclose(file);

	config->port = DEFAULT_PORT;
	config->path = DEFAULT_SERVE_PATH;
	config->address = DEFAULT_BIND_ADDRESS;
	config->serverName = DEFAULT_SERVER_NAME;
	config->uploadRoutes = DEFAULT_UPLOAD_ROUTES;
	config->maxThreads = DEFAULT_MAX_THREADS;
	parseUploadSize(DEFAULT_MAX_UPLOAD_SIZE, &config->maxUploadSize);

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

void storeCache(const AppCache *cache) {
	FILE *file = fopen(CACHEFILE, "wb");
	if (!file) return;
	fwrite(cache, 1, sizeof(AppCache), file);
	fclose(file);
}

static int parseUploadSize(const char* s, uint64_t *out) {
	if (!s) return 1;
	char* str = strdup(s);
	uint64_t num, multiplier;
	char *Kb = strchr(str, 'K'), *Mb = strchr(str, 'M'), *Gb = strchr(str, 'G');
	if (Kb) {
		*Kb = '\0';
		multiplier = 1024;
	} else if (Mb) {
		*Mb = '\0';
		multiplier = 1024 * 1024;
	} else if (Gb) {
		*Gb = '\0';
		multiplier = 1024 * 1024 * 1024;
	} else
		multiplier = 1;

	int r = parseU64(str, &num);
	free(str);
	if (r != 0) return 1;
	*out = (num * multiplier);
		
	return 0;
}

int parseU64(const char *str, uint64_t *out) {
	if (!str || !isdigit((unsigned char)str[0])) return 1;
	errno = 0;
	char *endptr = NULL;
	unsigned long long val = strtoull(str, &endptr, 10);
	if (errno == ERANGE || *endptr != '\0') return 1;
	*out = (uint64_t) val;
	return 0;
}
