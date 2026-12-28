#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <ctype.h>
#include <errno.h>

#include <formatter.h>
#include <cache-config.h>

#include <defs.h>
#include <windows.h>
#include <shlobj.h>


static int defaultConfig(config_t* cfg);
static int getRunningDir(char *out, size_t size);
static int parseUploadSize(const char* s, uint64_t *out);
int copyDir(const char *srcdir, const char *dstdir, BOOL failIfExists);


int loadConfig(config_t* config) {
  FILE *file = NULL;
  char status[512] = {0};
  char cfgpath[MAX_PATH] = {0};
  if (appDir(cfgpath, sizeof(cfgpath)-strlen(CONFIGFILE)-2) != 0) {
		snprintf(status, sizeof(status), "failed to load default config");
    goto invalid_config;
  }
  snprintf(cfgpath+strlen(cfgpath), sizeof(cfgpath), "\\" CONFIGFILE);

  // has internal logging
  if (defaultConfig(config) != 0) return 1;

  file = fopen(cfgpath, "r");
	if (!file) return generateConfig(config);

	int lineNo = 0;
	char _line[1024] = {0};
	while (fgets(_line, sizeof(_line), file) != NULL) {
		lineNo++;
		char *line = _line;
		if (line[strlen(line)-1] == '\n') line[strlen(line)-1] = '\0';

		size_t len = strlen(line);
		for (size_t i=0; i<len; i++) {
			if (!isspace((unsigned char)line[0]) || line[0] == EOF) break;
			line++;
		}
		if (strlen(line) <= 0 || line[0] == '#') continue;
#if NDEBUG != 1
    size_t llen = strlen(line) + 63;
		char *s = (char*) malloc(llen + 1);
		snprintf(s, llen, DEBUG_TAG CONFIGFILE "[%d]:- config line: '%s'\r\n", lineNo, line);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)s);
#endif

		//interpret config
		if (strncmp(line, KEY_PORT, strlen(KEY_PORT)) == 0) {
			char* port = line + strlen(KEY_PORT);
			if (!port) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No port specified", lineNo);
        goto invalid_config;
			}
      uint64_t p = 0;
			if (parseU64(port, &p) != 0 || p < 1 || p > 65535) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid port: '%d', port must be an integer in the range 1-65535"
          , lineNo, config->port
        );
        goto invalid_config;
			}
      config->port = (unsigned short) p;
		} else if (strncmp(line, KEY_BIND_ADDRESS, strlen(KEY_BIND_ADDRESS)) == 0) {
			char* addr = line + strlen(KEY_BIND_ADDRESS);
			if (!addr || strlen(addr) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No bind address specified", lineNo);
        goto invalid_config;
			}
			if (unQuote(&addr) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- unterminated quote '%s'", lineNo, addr);
        goto invalid_config;
      }

			if (strncmp(addr, "127.0.0.1", strlen("127.0.0.1")) == 0 || strncmp(addr, "localhost", strlen("localhost")) == 0) {
				config->address = "127.0.0.1";
			} else if (strncmp(addr, "0.0.0.0", strlen("0.0.0.0")) == 0) { 
				config->address = "0.0.0.0";
			} else {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid bind address: '%s', use (localhost|127.0.0.1|0.0.0.0)", lineNo, addr);
        goto invalid_config;
			}
		} else if (strncmp(line, KEY_PATH, strlen(KEY_PATH)) == 0) {
			char* path = line + strlen(KEY_PATH);
			if (!path || strlen(path) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No path specified", lineNo);
        goto invalid_config;
			}
			if (unQuote(&path) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- unterminated quote '%s'", lineNo, path);
        goto invalid_config;
      }

			struct __stat64 st;
			if (_stat64(path, &st) != 0 || !(st.st_mode & _S_IFDIR)) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid directory specified: '%s', use . for current directory", lineNo, path);
        goto invalid_config;
			}
			config->path = strdup(path);
		} else if (strncmp(line, KEY_SERVER_NAME, strlen(KEY_SERVER_NAME)) == 0) {
			char *serverName = line + strlen(KEY_SERVER_NAME);
			if (!serverName || strlen(serverName) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No name specified", lineNo);
        goto invalid_config;
			}
			if (unQuote(&serverName) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- unterminated quote '%s'", lineNo, serverName);
        goto invalid_config;
      }

			if (strlen(serverName) > MAX_SERVER_NAME_LEN) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- invalid server name: %s, server name maximum length is: %d",
					lineNo, serverName, MAX_SERVER_NAME_LEN
				);
        goto invalid_config;
			}
      config->serverName = strdup(serverName);
		} else if (strncmp(line, KEY_MAX_UPLOAD_SIZE, strlen(KEY_MAX_UPLOAD_SIZE)) == 0) {
			char *fsize = line+strlen(KEY_MAX_UPLOAD_SIZE);
			if (!fsize || strlen(fsize) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No upload size specified", lineNo);
        goto invalid_config;
			}
			if (unQuote(&fsize) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- unterminated quote '%s'", lineNo, fsize);
        goto invalid_config;
      }

			if (parseUploadSize(fsize, &config->maxUploadSize) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' invalid size specified, use suffix (K|M|G) else bytes", lineNo, fsize);
        goto invalid_config;
			}
		} else if (strncmp(line, KEY_UPLOAD_ROUTES, strlen(KEY_UPLOAD_ROUTES)) == 0) {
			char* routes = line + strlen(KEY_UPLOAD_ROUTES);
			if (!routes || strlen(routes) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No upload routes specified", lineNo);
        goto invalid_config;
			}
			if (unQuote(&routes) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- unterminated quote '%s'", lineNo, routes);
        goto invalid_config;
      }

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
        goto invalid_config;
			}
      if (routes[strlen(routes)-1] == ',') routes[strlen(routes)-1] = '\0';
			config->uploadRoutes = strdup(routes);
		} else if (strncmp(line, KEY_MAX_THREADS, strlen(KEY_MAX_THREADS)) == 0) {
			char *maxTStr = line + strlen(KEY_MAX_THREADS);
			if (!maxTStr || strlen(maxTStr) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No thread count specified", lineNo);
        goto invalid_config;
			}
			uint64_t maxThreads;
			if (parseU64(maxTStr, &maxThreads) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' invalid thread count specified", lineNo, maxTStr);
        goto invalid_config;
			}
			if (maxThreads < 1 || maxThreads > MAX_THREAD_COUNT) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' thread count must be in the range 1-%d", lineNo, maxTStr, MAX_THREAD_COUNT);
        goto invalid_config;
			}
			config->maxThreads = (LONG) maxThreads;
		} else if (strncmp(line, KEY_SOCKET_TIMEOUT_S, strlen(KEY_SOCKET_TIMEOUT_S)) == 0) {
			char *timeoutStr = line + strlen(KEY_SOCKET_TIMEOUT_S);
			if (!timeoutStr || strlen(timeoutStr) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No timeout specified", lineNo);
        goto invalid_config;
			}
			uint64_t timeout_s;
			if (parseU64(timeoutStr, &timeout_s) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' invalid timeout specified", lineNo, timeoutStr);
        goto invalid_config;
			}
			if (timeout_s < 1) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%s' timeout must be >0", lineNo, timeoutStr);
        goto invalid_config;
			}
      config->timeout_s = (DWORD) timeout_s;
		} else if (strncmp(line, KEY_ERROR_PAGE_TEMPLATE, strlen(KEY_ERROR_PAGE_TEMPLATE)) == 0) {
			char* errpage = line + strlen(KEY_ERROR_PAGE_TEMPLATE);
			if (!errpage || strlen(errpage) == 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- No error page template specified", lineNo);
        goto invalid_config;
			}
			if (unQuote(&errpage) != 0) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- unterminated quote '%s'", lineNo, errpage);
        goto invalid_config;
      }
			struct __stat64 st;
			if (_stat64(errpage, &st) != 0 || !(st.st_mode & _S_IFREG)) {
				snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- template file not found: '%s', comment line for defaults", lineNo, errpage);
        goto invalid_config;
			}
			config->errorPageTemp = strdup(errpage);
		} else {
      snprintf(status, sizeof(status)-1, CONFIGFILE "[%d]:- '%.400s' unknown config", lineNo, line);
      goto invalid_config;
		}
	}

	fclose(file);
	return 0;

invalid_config:
  if (file) fclose(file);
  PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
  return 1;
}

int unQuote(char** sp) {
	char *s = *sp;
	size_t len = strlen(s);
	// cleanup quotes
	if (len >= 2 && ((s[0] == '"' && s[len-1] == '"') ||	(s[0] == '\'' && s[len-1] == '\''))) {
		s[len-1] = '\0';
		*sp = s + 1;
		s = *sp;
		len = strlen(s);
	}

	if (len >= 2 && (s[0] == '"' || s[len-1] == '"' ||	s[0] == '\'' || s[len-1] == '\'')) return 1;
	return 0; 
}

int appDir(char *appdir, size_t size) {
  // get user home
  char homedir[MAX_PATH-60] = {0};
  if (FAILED(SHGetFolderPathA(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, homedir))) {
    // fall back on env
    const char *envhome = getenv("USERPROFILE");
    if (!envhome) return 1;
    snprintf(homedir, sizeof(homedir), "%s", envhome);
  }

  // build appdir
  snprintf(appdir, size, "%s\\." NAME, homedir);
  CreateDirectoryA(appdir, NULL);
  return 0;
}

int generateConfig(config_t* config) {
  char cfgpath[MAX_PATH] = {0};
  if (appDir(cfgpath, sizeof(cfgpath)-strlen(CONFIGFILE)-2) != 0) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to load default config"));
    return 1;
  }
  snprintf(cfgpath+strlen(cfgpath), sizeof(cfgpath), "\\" CONFIGFILE);

	FILE *file = fopen(cfgpath, "w");
	if (!file) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to open config file for writing"));
		return 1;
	}

	char conf[2048] = {0};
	snprintf(conf, sizeof(conf), 
		"# This is a config autogenerated by " NAME " web server application\n"
		"# Thanks for using " NAME " please do leave a feed back to help on improvements\n"
		"# [Documentation] https://github.com/Alpinine99/windows-gui-c-webserver\n"
		"# [Core Author] Alpinine99\n"
		"# \n"
		"# NOTE: the only acceptable format is KEY=VALUE and or KEY=\"VALUE\" for string values\n"
		"\n"
		"\n"
		"# The port is expected as a integer between 1-65535\n"
		KEY_PORT							      "%d\n"
		"\n"
		"# Bind addreses:\n"
		"#   localhost,127.0.0.1 only you computer\n"
		"#   0.0.0.0 your entire subnet if on a wifi connection accessible via your client ip e.g 192.168.10.4\n"
		KEY_BIND_ADDRESS			      "\"" DEFAULT_BIND_ADDRESS "\"\n"
		"\n"
		"# Server treats this as the root for your site it needs an index.html\n"
		"# Every subfolder in this needs an index.html too\n"
		KEY_PATH							      "\"%s\"\n"
		"\n"
		"# This is the server name attatched to every response\n"
		KEY_SERVER_NAME				      "\"" DEFAULT_SERVER_NAME "\"\n"
		"\n"
		"# Sizes go by 1000 -> 1000bytes, 10K -> 10Kb, 10M -> 10Mb, 1G -> 1Gb\n"
		"# Files above this will be rejected for uploads, and must be integer no floats\n"
		KEY_MAX_UPLOAD_SIZE		      "\"" DEFAULT_MAX_UPLOAD_SIZE "\"\n"
		"\n"
		"# Uploads routes are comma separated e.g \"/media,/uploads\"\n"
		"# These translates to paths relatice to website root\n"
		KEY_UPLOAD_ROUTES			      "\"" DEFAULT_UPLOAD_ROUTES "\"\n"
		"\n"
		"# Number on concurrent threads allowed\n"
		KEY_MAX_THREADS				      "%ld\n"
		"\n"
		"# Time in seconds to close stale connections\n"
		KEY_SOCKET_TIMEOUT_S        "%ld\n"
		"\n"
		"# This point to a html file template for error messages\n"
		"#   Should include " HTTP_CODE_PLACEHOLDER " and " HTTP_ERROR_PLACEHOLDER " place holders\n"
		"#   Make sure it not in site root, else will be reachable\n"
		"%s" KEY_ERROR_PAGE_TEMPLATE			"\"%s\"\n",
    config->port, config->path, config->maxThreads, config->timeout_s,
    config->errorPageTemp ? "" : "# ", config->errorPageTemp ? config->errorPageTemp : "C:\\path\\to\\error\\template.html"
	);

	fwrite(conf, 1, strlen(conf), file);
	fclose(file);
	return 0;
}


static int defaultConfig(config_t* cfg) {
  char appdir[MAX_PATH-50] = {0};
  char webdir[MAX_PATH-30] = {0};
  char errpage[MAX_PATH-30] = {0};
  char status[512] = {0};
  if (appDir(appdir, sizeof(appdir)) != 0) {
    snprintf(status, sizeof(status), "failed to resolve app directory");
    goto critical_error;
  }
  snprintf(webdir, sizeof(webdir), "%s\\" DEFAULT_SERVE_PATH, appdir);
  snprintf(errpage, sizeof(errpage), "%s\\" DEFAULT_ERROR_PAGE_TEMPLATE, appdir);

  struct __stat64 st;
  if (_stat64(webdir, &st) != 0) {
    char installdir[MAX_PATH-30], defaultWebdir[MAX_PATH-10];
    if (getRunningDir(installdir, sizeof(installdir)) != 0) {
      snprintf(status, sizeof(status), "failed to resolve install directory");
      goto critical_error;
    }
    snprintf(defaultWebdir, sizeof(defaultWebdir), "%s\\" DEFAULT_SERVE_PATH, installdir);
    if (_stat64(defaultWebdir, &st) != 0) {
      snprintf(status, sizeof(status), "defaults at %s not found, reinstall may be required", defaultWebdir);
      goto critical_error;
    }
    if (copyDir(defaultWebdir, webdir, TRUE) != 0) {
      snprintf(status, sizeof(status), "copy %s -> %s failed", defaultWebdir, webdir);
      goto critical_error;
    }
  }

	cfg->port           = DEFAULT_PORT;
	cfg->path           = strdup(webdir);
	cfg->address        = DEFAULT_BIND_ADDRESS;
	cfg->serverName     = DEFAULT_SERVER_NAME;
	cfg->uploadRoutes   = DEFAULT_UPLOAD_ROUTES;
	cfg->maxThreads     = DEFAULT_MAX_THREADS;
  cfg->timeout_s      = DEFAULT_SOCK_TIMEOUT_S;
  cfg->errorPageTemp  = (_stat64(errpage, &st) == 0) ? strdup(errpage) : NULL;
	parseUploadSize(DEFAULT_MAX_UPLOAD_SIZE, &cfg->maxUploadSize);
  return 0;

critical_error:
  PostMessageA(cfg->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
  return 1;
}

int copyDir(const char *srcdir, const char *dstdir, BOOL failIfExists) {
  WIN32_FIND_DATAA fd;
  char searchpath[MAX_PATH];

  // ensure destination exists
  if (!CreateDirectoryA(dstdir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return 1;

  snprintf(searchpath, sizeof(searchpath), "%s\\*", srcdir);
  HANDLE hFind = FindFirstFileA(searchpath, &fd);
  if (hFind == INVALID_HANDLE_VALUE) return 1;

  int err = 0;
  do {
    // skip . and .. to avoid infinite loop
    if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;

    char src[MAX_PATH], dst[MAX_PATH];
    snprintf(src, sizeof(src), "%s\\%.100s", srcdir, fd.cFileName);
    snprintf(dst, sizeof(dst), "%s\\%.100s", dstdir, fd.cFileName);
    
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (copyDir(src, dst, failIfExists) != 0) {
        err = 1; break;
      }
    } else {
      if (!CopyFileA(src, dst, failIfExists)) {
        if (!(failIfExists && GetLastError() == ERROR_FILE_EXISTS)) {
          err = 1; break;
        }
      }
    }
  } while (FindNextFileA(hFind, &fd));
  FindClose(hFind);
  return err;
}

static int getRunningDir(char *out, size_t size) {
  DWORD len = GetModuleFileNameA(NULL, out, size);
  if (len == 0 || len > size) return 1;
  char *lastslash = strrchr(out, '\\');
  if (!lastslash) return 1;
  *lastslash = '\0';
  return 0;
}

int loadCache(AppCache *cache) {
  char cachefile[MAX_PATH];
  if (appDir(cachefile, MAX_PATH-strlen(CACHEFILE)-2) != 0) return 1;
  snprintf(cachefile+strlen(cachefile), sizeof(cachefile), "\\" CACHEFILE);
	FILE *file = fopen(cachefile, "rb");
	if (!file) return 1;
	fread(cache, 1, sizeof(AppCache), file);
	fclose(file);
  if (cache->MAGIC != APP_CACHE_MAGIC ||
      cache->VERSION != APP_CACHE_VERSION) return 1;
  return 0;
}

void storeCache(AppCache *cache) {
  char cachefile[MAX_PATH];
  if (appDir(cachefile, MAX_PATH-strlen(CACHEFILE)-2) != 0) return;
  snprintf(cachefile+strlen(cachefile), sizeof(cachefile), "\\" CACHEFILE);
	FILE *file = fopen(cachefile, "wb");
	if (!file) return;
  cache->MAGIC = APP_CACHE_MAGIC;
  cache->VERSION = APP_CACHE_VERSION;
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
