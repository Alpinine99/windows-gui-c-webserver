#include <winsock2.h>
#include <ws2tcpip.h>

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include <process.h>
#include <windows.h>

// common definitions
#include <defs.h>

// dependencies
#include <cache-config.h>
#include <formatter.h>
#include <worker.h>

// core
#include <app.h>


volatile LONG threadCount = 0;
volatile LONG g_tmp_seq = 0;
unsigned __stdcall App(void *arg);
static volatile bool stopProcess = false;

int startApp(HWND hwnd, void *arg) {
	config_t *config = (config_t*) malloc(sizeof(config_t));
	if (!config) return 1;
	if (loadConfig(config) != 0) {
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error("failed to load config file, check and restart"));
		return 1;
	}
	config->hwnd = hwnd;

	char *arguments = (char*) arg;
#if NDEBUG != 1
  if (strlen(arguments) > 0) {
    char *text = (char*) malloc(strlen(arguments) + 32);
    snprintf(text, 255, DEBUG_TAG "arguments=%s\r\n", ts, arguments);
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
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(FLAG_PORT ":- No port specified"));
				return 1;
			}
			config->port = atoi(port);
			if (config->port <= 0 || config->port >= 65535) {
				snprintf(status, bufSize, FLAG_PORT ":- invalid port: '%d', port must be an integer in the range 1-65535", config->port);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, bufSize, "PORT=%d", config->port);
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
				snprintf(status, bufSize, FLAG_BIND ":- invalid bind address: '%s', valid addresses (localhost,127.0.0.1,0.0.0.0)", addr);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, bufSize, "ADDRESS=%s", config->address);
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

			struct _stat64 st;
			if (_stat64(path, &st) != 0 || !(st.st_mode & _S_IFDIR)) {
				snprintf(status, bufSize, FLAG_PATH ":- invalid directory specified: '%s', use . for current directory", path);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			config->path = strdup(path);
			snprintf(status, bufSize, "PATH=%s", path);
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
				snprintf(status, bufSize, FLAG_NAME ":- invalid server name: %s, server name maximum length is: %d", config->serverName, MAX_SERVER_NAME_LEN);
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
				return 1;
			}
			snprintf(status, bufSize, "SERVER_NAME=%s", config->serverName);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)configSuccessful(status));
		} else {
			snprintf(status, bufSize, "%s:- unknown flag", tok);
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
		snprintf(status, bufSize, "failed to start app thread, code=%d", (int) hThread);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)error(status));
		free(config);
		return 1;
	}
	return 0;
}

unsigned __stdcall App(void *arg) {
	config_t *config = (config_t*) arg;
	char* s = (char*) malloc(512);
	snprintf(s, 511, 
		"config = {\r\n"
		"  .port=%d,\r\n"
		"  .address=%s,\r\n"
		"  .path=%s,\r\n"
		"  .name=%s,\r\n"
		"  .maxThreads=%ld,\r\n"
		"  .timeout_s=%ld,\r\n"
		"  .uploadRoutes=%s,\r\n"
		"  .maxUploadSize=%zu\r\n"
		"}\r\n", config->port, config->address, config->path,
		config->serverName, config->maxThreads, config->timeout_s,
    config->uploadRoutes,	config->maxUploadSize
	);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)s);

	// driver  initialization
	WSADATA wsa;
	SOCKET server = INVALID_SOCKET;
	char errorBuf[128] = {0};
	char logBuf[128] = {0};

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
	while (!stopProcess) {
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
	closesocket(server);
	WSACleanup();
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo("exiting as per user command ..."));
	free(config);
	return 0;

cleanup_error:
	closesocket(server);
	WSACleanup();
	PostMessageA(config->hwnd, WM_APP_RUNTIME_ERROR, 0, (LPARAM)runtimeError(errorBuf));
	free(config);
	return 1;
}

void stopApp(void) {
	stopProcess = true;
}
