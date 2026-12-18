#include <worker.h>
#include <request.h>
#include <response.h>
#include <sys/stat.h>
#include <time.h>
#include <wchar.h>


req_header_t* parseHeader(char* reqBuf);
char* formatHeader(req_header_t* header);
char* cleanSpace(char* s);
int sockWrite(SOCKET client, char* data, size_t dlen, char** error);
int serveFile(SOCKET sock, char* path, config_t* config);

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
		else snprintf(logBuf, 128, "recv error code: %d", WSAGetLastError());
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
	} else {
		reqBuf[n] = '\0';

		// header parsing
		req_header_t* header = parseHeader(reqBuf);
#if NDEBUG != 1
		logBuf = formatHeader(header);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logBuf);
#endif

		serveFile(client, header->path, config);
		if (header) free(header);
	}

	closesocket(client);
	free(param);
	return 0;
}

int  serveFile(SOCKET sock, char* path, config_t* config) {
	/*
	 * return 0 # success
	 * return 1 # internal error
	 * return 2 # not found
	 * return 3 # unauthorised
	*/
	if (strncmp(path, "/", strlen(path)) == 0) path = "index.html";
	if (path[0] == '/') path++;
	struct _stat64 st;
	size_t flen = wcslen(config->path) + strlen(path) + 2;
	char* fullpath = (char*) malloc(flen); 
	snprintf(fullpath, flen, "%ls\\%s", config->path, path);

	char *error, *mime = NULL;
	FILE *file = NULL;
	int errcode = 0;

	WINPATH fpath;
	if (MultiByteToWideChar(
		CP_ACP, 0, fullpath, -1,
		fpath, MAX_PATH
	) == 0) {
		error = (char*) malloc(128);
		snprintf(error, 127, "path conversion failed");
		errcode = 1;
		goto exit_error;
	}

	// convert realpath

	// check if forbidden

	// check if file is present
	DWORD attrs = GetFileAttributesW(fpath);
	if (_stat64(fullpath, &st) != 0 || !(st.st_mode & _S_IFREG)) {
		error = (char*) malloc(128);
		snprintf(error, 127, "file: '%s' not found", fullpath);
		errcode = 2;
		goto exit_error;
	}

	// get mime type
	mime = strcasecmp(fullpath + (strlen(fullpath) - strlen(".html")), ".html")  == 0 ? MIME_html :
				strcasecmp(fullpath + (strlen(fullpath) - strlen(".css")), ".css")     == 0 ? MIME_css :
				strcasecmp(fullpath + (strlen(fullpath) - strlen(".js")), ".js")       == 0 ? MIME_js :
				strcasecmp(fullpath + (strlen(fullpath) - strlen(".json")), ".json")   == 0 ? MIME_json :
				strcasecmp(fullpath + (strlen(fullpath) - strlen(".txt")), ".txt")     == 0 ? MIME_plain : 
				MIME_raw;

	// serve file
	file = fopen(fullpath, "rb");
	if (!file) {
		error = (char*) malloc(128);
		snprintf(error, 127, "failed to open file");
		errcode = 1;
		goto exit_error;
	} else {
		char *resp = resp_header(OK, mime, NULL, st.st_size);
		sockWrite(sock, resp, strlen(resp), NULL);
		// 32 kb chunk
		size_t sent = 0, chunkSize = 1024 * 32;
		char* chunk = (char*) malloc(chunkSize);
		while (sent < st.st_size) {
			size_t r = ((st.st_size - sent) > chunkSize) ? chunkSize : st.st_size - sent;
			fread(chunk, 1, r, file);
			int snt = sockWrite(sock, chunk, r, &error);
			if (snt < 0) {
				PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(error));
				break;
			}
			sent += snt;
			// set cursor to the sent bytes offset
			fseek(file, sent, SEEK_SET);
		}
		free(chunk);
		fclose(file);
	}

	error = (char*) malloc(128);
	snprintf(error, 127, "%s OK", fullpath);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(error));

	return 0;

exit_error:
	char *e;
	switch(errcode) {
		case 2: e = "File not found"; break;
		case 3: e = "Unauthorized"; break;
		case 1: 
		default: e = "Internal server error, inform site admin";
	};
	int code = errcode == 2 ? NOT_FOUND : SERVER_ERROR;
	char* resp = resp_header(code, MIME_plain, e, strlen(e));
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(error));
	sockWrite(sock, resp, strlen(resp), NULL);	
	return errcode;
}

int sockWrite(SOCKET client, char* data, size_t dlen, char** error) {
	int n = send(client, data, dlen, 0);
	if (n == SOCKET_ERROR) {
		if (error) {
			*error = (char*) malloc(128);
			snprintf(*error, 128, "send: %d", WSAGetLastError());
		}
		return -1;
	}
	return n;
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

char* resp_header(http_resp_code_t code, const char* mime, char* data, long dlen) {
	char* codestr = code == 200 ? "OK" :
									code == 404 ? "Not Found" :
									code == 501 ? "Internal Server Error" :
									code == 401 ? "Unauthorized" : "Uknown Error";

	char date[32];
	time_t now = time(NULL);
	struct tm *gmt = gmtime(&now);
	strftime(date, sizeof(date), "%a, %d %b %Y %H:%M:%S GMT", gmt);

	char* resp = (char*) malloc(1024 + dlen);
	snprintf(resp, 1024 + dlen - 1, 
		"HTTP/1.1 %d %s\r\n"
		"Date: %s\r\n"
		"Content-Type: %s; charset=utf-8\r\n"
		"Content-Length: %d\r\n"
		"Server: " NAME "\r\n"
		"Cache-Control: no-cache\r\n\r\n"
		"%s\0",
		code, codestr, date, mime, dlen, data ? data : ""
	);
	return resp;
}

