#include <winsock2.h>
#include <ws2tcpip.h>

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include <process.h>
#include <windows.h>

// dependencies
#include <cache-config.h>
#include <formatter.h>
#include <worker.h>

// common definitions
#include <defs.h>

// core
#include <app.h>


volatile LONG threadCount = 0;
volatile LONG g_tmp_seq = 0;
unsigned __stdcall App(void *arg);
static volatile int stopProcess = 0;
static SOCKET server = INVALID_SOCKET;

int startApp(HWND hwnd, void *arg) {
	config_t *config = (config_t*) malloc(sizeof(config_t));
	if (!config) return 1;
	config->hwnd = hwnd;

	if (loadConfig(config) != 0) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to load config file, check and restart"));
		return 1;
	}

	char *arguments = (char*) arg;
#if NDEBUG != 1
  if (strlen(arguments) > 0) {
    size_t len = strlen(arguments) + 32;
    char *text = (char*) malloc(len + 1);
    snprintf(text, len, DEBUG_TAG "arguments=%s\r\n", arguments);
    PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)text);
  }
#endif

	// interpret arguments
  char status[256] = {0};
  size_t bufSize = sizeof(status)-1;
	const char* sep = " ";
	char* tok = strtok(arguments, sep);
	while (tok) {
		if (strncmp(tok, FLAG_HELP, strlen(FLAG_HELP)) == 0) {
			// help command
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)helpPage());
			return 0;
		} else if (strncmp(tok, FLAG_PORT, strlen(FLAG_PORT)) == 0) {
			// get port
			char* port = strtok(NULL, sep);
			if (!port) {
				sprintf(status, FLAG_PORT ":- No port specified");
        goto exit_err;
			}
			if (parseU64(port, (uint64_t*) &config->port) != 0 || config->port <= 0 || config->port >= 65535) {
				snprintf(status, bufSize, FLAG_PORT ":- invalid port: '%d', port must be an integer in the range 1-65535", config->port);
        goto exit_err;
			}
			snprintf(status, bufSize, "PORT=%d", config->port);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else if (strncmp(tok, FLAG_BIND, strlen(FLAG_BIND)) == 0) {
			// bind address
			char* addr = strtok(NULL, sep);
			if (!addr) {
			  sprintf(status, FLAG_BIND ":- No bind address specified");
        goto exit_err;
			}
      if (unQuote(&addr) != 0) {
				snprintf(status, bufSize, FLAG_PATH ":- unterminated quote: '%s'", addr);
        goto exit_err;
      }

			if (strncmp(addr, "127.0.0.1", strlen("127.0.0.1")) == 0 ||
          strncmp(addr, "localhost", strlen("localhost")) == 0) config->address = "127.0.0.1";
			else if (strncmp(addr, "0.0.0.0", strlen("0.0.0.0")) == 0) config->address = "0.0.0.0";
			else {
				snprintf(status, bufSize, FLAG_BIND ":- invalid bind address: '%s', valid addresses (localhost,127.0.0.1,0.0.0.0)", addr);
        goto exit_err;
			}
			snprintf(status, bufSize, "ADDRESS=%s", config->address);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else if (strncmp(tok, FLAG_PATH, strlen(FLAG_PATH)) == 0) {
			// handle path
			char* path = strtok(NULL, sep);
			if (!path) {
				sprintf(status, FLAG_PATH ":- No path specified");
        goto exit_err;
			}
      if (unQuote(&path) != 0) {
				snprintf(status, bufSize, FLAG_PATH ":- unterminated quote: '%s'", path);
        goto exit_err;
      }

			struct _stat64 st;
			if (_stat64(path, &st) != 0 || !(st.st_mode & _S_IFDIR)) {
				snprintf(status, bufSize, FLAG_PATH ":- invalid directory specified: '%s', use . for current directory", path);
        goto exit_err;
			}
			config->path = strdup(path);
			snprintf(status, bufSize, "PATH=%s", path);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else if (strncmp(tok, FLAG_NAME, strlen(FLAG_NAME)) == 0) {
			// handle server name
			char *serverName = strtok(NULL, sep);
			if (!serverName) {
				sprintf(status, FLAG_NAME ":- No name specified");
        goto exit_err;
			}
      if (unQuote(&serverName) != 0) {
				snprintf(status, bufSize, FLAG_PATH ":- unterminated quote: '%s'", serverName);
        goto exit_err;
      }

			if (strlen(serverName) > MAX_SERVER_NAME_LEN) {
				snprintf(status, bufSize, FLAG_NAME ":- invalid server name: %s, len <= %d", serverName, MAX_SERVER_NAME_LEN);
        goto exit_err;
			}
      config->serverName = strdup(serverName);
			snprintf(status, bufSize, "SERVER_NAME=%s", config->serverName);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else {
			snprintf(status, bufSize, "%s:- unknown flag", tok);
      goto exit_err;
		}
		tok = strtok(NULL, sep);
	}

  stopProcess = 0;
	uintptr_t hThread = _beginthreadex(
		NULL, 0, App, config, 0, NULL
	);

	if (hThread != 0) {
		CloseHandle((HANDLE) hThread);
	} else {
		// thread creation failed
		snprintf(status, bufSize, "failed to start app thread, code=%d", (int) hThread);
    stopProcess = -1;
    goto exit_err;
	}
	return 0;

exit_err:
  PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
  free(config);
  return 1;
}

unsigned __stdcall App(void *arg) {
	config_t *config = (config_t*) arg;
	char errorBuf[128] = {0};
	char logBuf[512] = {0};
	snprintf(logBuf, sizeof(logBuf), 
		"Loaded confurations: \r\n"
    "---------- CONFIG ----------\r\n"
    "  PORT=%d\r\n"
    "  BIND_ADDRESS=%s\r\n"
    "  WEB_ROOT=%s\r\n"
    "  SERVER_NAME=%s\r\n"
		"  MAXIMUM_THREAD_POLL=%ld\r\n"
    "  SOCKET_TIMEOUT_SECONDS=%ld\r\n"
    "  UPLOADS_PATH=%s\r\n"
		"  MAXIMUM_UPLOAD_SIZE=%zu\r\n"
    "  ERROR_PAGE_TEMPLATE=%s\r\n"
		"----------------------------\r\n",
    config->port, config->address, config->path,
		config->serverName, config->maxThreads, config->timeout_s,
    config->uploadRoutes,	config->maxUploadSize, config->errorPageTemp
	);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(logBuf));

	// driver  initialization
	WSADATA wsa;

	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
		PostMessageA(config->hwnd, WM_APP_RUNTIME_ERROR, 0, (LPARAM)runtimeError("WSAStartup failed"));
		return 1;
	}

	// socket init
	server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (server == INVALID_SOCKET) {
		WSACleanup();
		PostMessageA(config->hwnd, WM_APP_RUNTIME_ERROR, 0, (LPARAM)runtimeError("Socket creation failed"));
		return 1;
	}	

	// server address
	struct sockaddr_in addr = {0};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(config->port);
	if (strncmp(config->address, "0.0.0.0", strlen("0.0.0.0")) == 0)
		addr.sin_addr.s_addr = htonl(INADDR_ANY);
	else
		InetPtonA(AF_INET, "127.0.0.1", &addr.sin_addr);

	// bind address
	if (bind(server, (struct sockaddr*) &addr, sizeof(addr)) == SOCKET_ERROR) {
		snprintf(errorBuf, sizeof(errorBuf)-1, "bind: %d", WSAGetLastError());
		goto cleanup_error;
	}

	// listen for connections
	if (listen(server, SOMAXCONN) == SOCKET_ERROR) {
		snprintf(errorBuf, sizeof(errorBuf)-1, "listen: %d", WSAGetLastError());
		goto cleanup_error;
	}

	snprintf(logBuf, sizeof(logBuf)-1, "Server running on http://%s:%d", config->address, config->port);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(logBuf));

	struct sockaddr_in caddr = {0};
	socklen_t len = sizeof(caddr);
  DWORD timeout_ms = config->timeout_s * 1000;
  while (stopProcess == 0) {
		LONG count = InterlockedCompareExchange(&threadCount, 0, 0);
		if (count > config->maxThreads) {
			snprintf(logBuf, sizeof(logBuf)-1, "Thread poll limit reached");
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
			Sleep(5);
			continue;
		}

		// webserver
		SOCKET client = accept(server, (struct sockaddr*) &caddr, &len);
		if (client == INVALID_SOCKET) {
			snprintf(logBuf, sizeof(logBuf)-1, "accept: %d", WSAGetLastError());
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
			continue;
		}

    // set read timeout
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char*) &timeout_ms, sizeof(timeout_ms));
		
		worker_params_t* param = (worker_params_t*) malloc(sizeof(worker_params_t));
		if (!param) {
			snprintf(logBuf, sizeof(logBuf)-1, "failed to create thread param");
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
			closesocket(client);
			continue;
		}
		param->sock = client;
		param->config = config;
		param->id = (int) threadCount;
		param->threadCount = &threadCount;
		param->g_tmp_seq = &g_tmp_seq;
		InetNtopA(AF_INET, &caddr.sin_addr, param->ip, INET_ADDRSTRLEN);

#if NDEBUG != 1
		// log connection
		snprintf(logBuf, sizeof(logBuf)-1, "new connection %s:%d", param->ip, ntohs(caddr.sin_port));
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(logBuf));
#endif

		// increment thread count
		InterlockedIncrement(&threadCount);

		// spin worker
		uintptr_t hThread = _beginthreadex(
			NULL, 0, worker, param, 0, NULL
		);

		if (hThread != 0) {
#if NDEBUG != 1
			snprintf(logBuf, sizeof(logBuf)-1, "worker started for %s, id=%d", param->ip, param->id);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(logBuf));
#endif
			CloseHandle((HANDLE) hThread);
		} else {
			// thread creation failed
			snprintf(logBuf, sizeof(logBuf)-1, "failed to start worker thread for %s, code=%d", param->ip, (int) hThread);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(logBuf));
			InterlockedDecrement(&threadCount);
			closesocket(client);
			free(param);
		}
	}
	
	// clean exit
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo("exiting as per user command ..."));
  if (server != INVALID_SOCKET) closesocket(server);
	WSACleanup();
	free(config);
  stopProcess = -1;
	return 0;

cleanup_error:
	PostMessageA(config->hwnd, WM_APP_RUNTIME_ERROR, 0, (LPARAM)runtimeError(errorBuf));
  if (server != INVALID_SOCKET) closesocket(server);
	WSACleanup();
	free(config);
  stopProcess = -1;
	return 1;
}

int stopApp(void) {
  if (stopProcess != 0 || server == INVALID_SOCKET) return 1;
  closesocket(server);
  stopProcess = 1;
  while (stopProcess == 1) Sleep(10);
  return 0;
}
