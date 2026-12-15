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
	char* s = (char*) malloc(512);
	snprintf(s, 512, 
		"config = {\r\n"
		"  .port=%d,\r\n"
		"  .address=%s,\r\n"
		"  .path=%ls,\r\n"
		"  .name=%s\r\n"
		"}\r\n", config->port, config->address, config->path, config->serverName
	);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)s);

	// driver  initialization
	WSADATA wsa;
	SOCKET server = INVALID_SOCKET;
	char* errorBuf = NULL;
	char* logBuf = NULL;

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
		errorBuf = (char*) malloc(128);
		snprintf(errorBuf, 128, "bind: %d", WSAGetLastError());
		goto cleanup_error;
	}

	// listen for connections
	if (listen(server, SOMAXCONN) == SOCKET_ERROR) {
		errorBuf = (char*) malloc(128);
		snprintf(errorBuf, 128, "listen: %d", WSAGetLastError());
		goto cleanup_error;
	}

	logBuf = (char*) malloc(128);
	snprintf(logBuf, 128, "Server running on http://%s:%d", config->address, config->port);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(logBuf));

	while (!stopProcess) {
		// webserver
		struct sockaddr_in caddr = {0};
		socklen_t len = sizeof(caddr);
		SOCKET client = accept(server, (struct sockaddr*) &caddr, &len);
		if (client == INVALID_SOCKET) {
			logBuf = (char*) malloc(128);
			snprintf(logBuf, 128, "accept: %d", WSAGetLastError());
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
			continue;
		}
		
		// log connection
		char ip[INET_ADDRSTRLEN] = {0};
		InetNtopA(AF_INET, &caddr.sin_addr, ip, INET_ADDRSTRLEN);
		logBuf = (char*) malloc(128);
		snprintf(logBuf, 128, "new connection %s:%d", ip, ntohs(caddr.sin_port));
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(logBuf));

		// handle request
		int n;
		char reqBuf[1024] = {0};
		if ((n = recv(client, reqBuf, sizeof(reqBuf), 0)) <= 0) {
			logBuf = (char*) malloc(128);
			if (n == 0) snprintf(logBuf, 128, "recv: client disconnected");
			else snprintf(logBuf, 128, "recv: %d", WSAGetLastError());
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
		} else {
			reqBuf[n] = '\0';
			logBuf = (char*) malloc(1024 + 512);
			snprintf(logBuf, 1024 + 512, 
				"----------- request body -----------\r\n"
				"%s\r\n"
				"------------------------------------\r\n",
				reqBuf
			);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logBuf);

			char resp[] = "HTTP/1.0 200 \r\n"
										"Content-Type: text/html; charset=UTF-8\r\n\r\n"
										"<h1><strong>Hello</strong>, This is a simple test site !!! </h1>";
			n = send(client, resp, sizeof(resp)-1, 0);
			if (n == SOCKET_ERROR) {
				logBuf = (char*) malloc(128);
				snprintf(logBuf, 128, "send: %d", WSAGetLastError());
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
			}
		}

		closesocket(client);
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

