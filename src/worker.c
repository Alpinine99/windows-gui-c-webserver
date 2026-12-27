#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ws2tcpip.h>

#include <worker.h>
#include <methods.h>
#include <formatter.h>
#include <res-req.h>

#include <defs.h>
#include <windows.h>


http_resp_code_t server(const worker_params_t* info, const req_header_t* header, const config_t* config);

unsigned __stdcall worker(void* a) {
	worker_params_t* param = (worker_params_t*) a;
	const config_t* config = param->config;
	SOCKET client = param->sock;

	// handle request
  req_header_t *header;
	char logBuf[128] = {0};
  http_resp_code_t code = readHeader(param, &header);
  if (code != OK) {
    // error reading header
    snprintf(logBuf, sizeof(logBuf)-1, "ERR incomplete %d %s", code, interpretCode(code));
    PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(param, logBuf));
	} else {
#if NDEBUG != 1
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)formatHeader(header));
#endif

    server(param, header, config);
    freeHeader(header);
	}

	InterlockedDecrement(param->threadCount);
	closesocket(client);
	free(param);
	return 0;
}

http_resp_code_t server(const worker_params_t* info, const req_header_t* header, const config_t* config) {
  http_resp_code_t code = NOT_IMPLEMENTED;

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

__return_serve:
  if (code == NOT_IMPLEMENTED) {
    const char* e = "Not Implemented";
    httpReply(info, code, MIME_plain, e, strlen(e), NULL);
  }
  char logBuf[128] = {0};
  snprintf(logBuf, sizeof(logBuf), "%s %s %d %s", header->method, header->path, code, interpretCode(code));
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

	return code;
}

char* logRequest(const worker_params_t* info, const char buf[]) {
	size_t len = strlen(buf) + 31;
	char log[len + 1];
	snprintf(log, len, "%s %s", info->ip, buf);
	return logInfo(log);
}
