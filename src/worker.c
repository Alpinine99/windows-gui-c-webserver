#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ws2tcpip.h>

#include <defs.h>
#include <formatter.h>

#include <worker.h>
#include <methods.h>
#include <windows.h>


http_resp_code_t server(const worker_params_t* info, const req_header_t* header, const config_t* config);

unsigned __stdcall worker(void* a) {
	worker_params_t* param = (worker_params_t*) a;
	SOCKET client = param->sock;
	const config_t* config = param->config;
	// handle request
	int n;
	http_resp_code_t code = METHOD_NOT_ALLOWED;
	char* resp = NULL;
	char reqBuf[1024] = {0};
	char logBuf[128] = {0};
	if ((n = recv(client, reqBuf, sizeof(reqBuf), 0)) <= 0) {
		if (n == 0) snprintf(logBuf, sizeof(logBuf)-1, "recv: client disconnected");
		else snprintf(logBuf, sizeof(logBuf)-1, "recv error code: %d", WSAGetLastError());
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
	} else {
		// header parsing
		req_header_t* header = parseHeader(reqBuf, n);
		if (!header) {
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning("failed to interpret headers"));
			goto cleanup;
		}
#if NDEBUG != 1
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)formatHeader(header));
#endif

    char *methods;
    allowedMethods(NULL, NULL, &methods);
    // method supported
    if (strstr(methods, header->method)) {
      server(param, header, config);
    } else {
      const char* e = "Not Implemented";
      code = NOT_IMPLEMENTED;
      snprintf(logBuf, sizeof(logBuf)-1, "%s %s %d %s", header->method, header->path, code, e);
      PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(param, logBuf));
      resp = resp_header(code, MIME_plain, e, strlen(e), config, "");
      if (resp) send(client, resp, strlen(resp), 0);
      if (resp) free(resp);
		}

		if (header) free(header);
    if (methods) free(methods);
	}

cleanup:
	InterlockedDecrement(param->threadCount);
	closesocket(client);
	free(param);
	return 0;
}

http_resp_code_t server(const worker_params_t* info, const req_header_t* header, const config_t* config) {
  http_resp_code_t code = OK;
  // handle put
	if (strcasecmp(header->method, "PUT") == 0 || strcasecmp(header->method, "PATCH") == 0) {
    code = httpPatPut(info, header, config);
		goto __return_serve;
  }

	// handle OPTIONS
	if (strcasecmp(header->method, "OPTIONS") == 0) {
    req_header_t *cheader = (req_header_t*) malloc(sizeof(req_header_t));
    memcpy(cheader, header, sizeof(req_header_t));
    if (strcmp(cheader->path, "*") == 0)
      cheader->path = "/";
    code = httpHeadOptGet(info, cheader, config);
    free(cheader);
		goto __return_serve;
  }

  // handle get
	if (strcasecmp(header->method, "GET") == 0 || strcasecmp(header->method, "HEAD") == 0) {
    code = httpHeadOptGet(info, header, config);
		goto __return_serve;
  }

  // handle delete
	if (strcasecmp(header->method, "DELETE") == 0) {
    code = httpDelete(info, header, config);
    goto __return_serve;
  }

  // handle patch


__return_serve:
  char logBuf[128] = {0};
  snprintf(logBuf, sizeof(logBuf), "%s %s %d %s", header->method, header->path, code, interpretCode(code));
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

	return code;
}

char* logRequest(const worker_params_t* info, const char buf[]) {
	size_t len = strlen(buf) + 31;
	char log[len + 1];
	snprintf(log, len, "(poll:%ld) %d#%s %s", *info->threadCount, info->id, info->ip, buf);
	return logInfo(log);
}
