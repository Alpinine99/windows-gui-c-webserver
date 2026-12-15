#include <worker.h>
#include <request.h>


req_header_t* parseHeader(char* reqBuf);
char* formatHeader(req_header_t* header);
char* cleanSpace(char* s);


unsigned __stdcall worker(void* a) {
	worker_params_t* param = (worker_params_t*) a;
	SOCKET client = param->sock;
	config_t* config = param->config;
	// handle request
	int n;
	char reqBuf[1024] = {0};
	char* logBuf = NULL;
	if ((n = recv(client, reqBuf, sizeof(reqBuf), 0)) <= 0) {
		logBuf = (char*) malloc(128);
		if (n == 0) snprintf(logBuf, 128, "recv: client disconnected");
		else snprintf(logBuf, 128, "recv: %d", WSAGetLastError());
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
	} else {
		reqBuf[n] = '\0';

		// header parsing
		req_header_t* header = parseHeader(reqBuf);
		logBuf = formatHeader(header);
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
		if (header) free(header);
	}

	closesocket(client);
	free(param);
	return 0;
}

char* cleanSpace(char* s) {
	int len = strlen(s);
	for (int i=0; i<len; i++) {
		if (!isspace((unsigned int) s[0])) break;
		s++;
	}
	if (!s || strlen(s) <= 0) s = NULL;
	return s;
}

char* formatHeader(req_header_t* header) {
	char* buf = (char*) malloc(1024 + 512);
	snprintf(buf, 1024 + 511, 
		"---------- header ----------\r\n"
		"[METHOD] %s\r\n"
		"[PATH] %s\r\n"
		"[VERSION] %s\r\n"
		"[HOST] %s\r\n"
		"[ACCEPT] %s\r\n"
		"[REFERRER] %s\r\n"
		"[USER-AGENT] %s\r\n"
		"[OPTIONS] %s\r\n"
		"----------------------------\r\n",
		header->method, header->path, header->version, 
		header->host, header->accept, header->referer, header->userAgent, header->options
	);
	return buf;
}

req_header_t* parseHeader(char* reqBuf) {
	req_header_t* header = (req_header_t*) malloc(sizeof(req_header_t));
	header->method		= NULL;
	header->path			= NULL;
	header->version		= NULL;
	header->host			= NULL;
	header->referer		= NULL;
	header->accept		= NULL;
	header->userAgent	= NULL;
	header->options		= NULL;
	
	const char *del = "\r\n";
	char *ctx;
	// strtok_s(char *_Str,const char *_Delim,char **_Context)
	char *method_path_version = strdup(strtok_s(reqBuf, del, &ctx));
	char *tok = strtok_s(NULL, del, &ctx);
	char *cln;
	while (tok) {
		if (strncasecmp(tok, key_host, strlen(key_host)) == 0) {
			tok += strlen(key_host);
			cln = cleanSpace(tok);
			header->host = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_accept, strlen(key_accept)) == 0) {
			tok += strlen(key_accept);
			cln = cleanSpace(tok);
			header->accept = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_referer, strlen(key_referer)) == 0) {
			tok += strlen(key_referer);
			cln = cleanSpace(tok);
			header->referer = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_user_agent, strlen(key_user_agent)) == 0) {
			tok += strlen(key_user_agent);
			cln = cleanSpace(tok);
			header->userAgent = cln ? strdup(cln) : NULL;
		} else {
			// passing the rest to options
			int offset, size = strlen(tok) + 3;
			if (header->options) {
				offset = strlen(header->options);
				size_t len = offset + size;
				char* opts = (char*) malloc(len);
				memcpy(opts, header->options, len);
				free(header->options);
				header->options = opts;
			} else {
				offset = 0;
				header->options = (char*) malloc(size);
			}
			snprintf(header->options + offset, size, "%s\r\n", tok);
		}
		tok = strtok_s(NULL, del, &ctx);
	}

	header->method = strdup(strtok_s(method_path_version, " ", &ctx));
	header->path = strdup(strtok_s(NULL, " ", &ctx));
	header->version = strdup(strtok_s(NULL, " ", &ctx));
	free(method_path_version);

	return header;
}

