#include <worker.h>
#include <sys/stat.h>
#include <ctype.h>
#include <time.h>


int sockWrite(SOCKET client, char* data, size_t dlen, char** error);
int serveFile(worker_params_t* info, req_header_t* header, config_t* config);
char* resolveSafePath(char* path, config_t* config);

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

		char* logBuf = (char*) malloc(128);

		if (strcasecmp(header->method, "GET") == 0) {
			serveFile(param, header, config);
		} else {
			snprintf(logBuf, 127, "%s %s %s", param->ip, header->method, header->path);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
			char* s = "Method not implemented";
			char* resp = resp_header(NOT_IMPLEMENTED, MIME_plain, s, strlen(s));
			sockWrite(client, resp, strlen(resp), NULL);
		}

		if (header) free(header);
	}

	closesocket(client);
	free(param);
	return 0;
}

char* resolveSafePath(char* path, config_t* config) {
	char root[MAX_PATH] = {0};
	char combined[MAX_PATH] = {0};
	char target[MAX_PATH] = {0};

	// ensure path starts with '/'
	if (!path || path[0] != '/') return NULL;
	// reject alternative data stream "/index.html::$DATA"
	if (strchr(path, ':') != NULL) return NULL;
	// absolute path
	if (_fullpath(root, config->path, MAX_PATH) == NULL) return NULL;
	// remove trailing '\\'
	size_t rootLen = strlen(root);
	if (rootLen > 3 && root[rootLen-1] == '\\') {
		root[rootLen-1] = '\0';
		rootLen--;
	}
	// resolve for path length
	int n = snprintf(combined, MAX_PATH, "%s\\%s", root, path+1);
	if (n < 0 || (size_t)n >= MAX_PATH) return NULL;
	// resolve ../ and ./
	if (_fullpath(target, combined, MAX_PATH) == NULL) return NULL;
	// check file in safe root path caseinsitive
	if (_strnicmp(root, target, rootLen) != 0) return NULL;
	// prevent sibling-directory bypass "C:\www" and target is "C:\www-secret"
	if (target[rootLen] != '\0' && target[rootLen] != '\\') return NULL;

	// remove trailing '\\'
	size_t targetLen = strlen(target);
	if (target[targetLen-1] == '\\')
		target[targetLen-1] = '\0';
	return strdup(target);
}

int serveFile(worker_params_t* info, req_header_t* header, config_t* config) {
	/*
	 * return 0 # success
	 * return 1 # internal error
	 * return 2 # not found
	 * return 3 # unauthorised
	 * return 4 # socket error
	 * return 5 # bad request
	*/

	struct _stat64 st;
	char* fullpath, *logBuf, *mime = NULL;
	FILE *file = NULL;
	int errcode = 0;
	size_t flen;

	// decode url
	char* path = decodeUri(header->path);
	if (!path) {
		logBuf = (char*) malloc(128);
		snprintf(logBuf, 127, "malformated uri");
		errcode = 5;
		goto exit_error;
	}

	// check if forbidden
	fullpath = resolveSafePath(path, config);
	if (!fullpath) {
		logBuf = (char*) malloc(128);
		snprintf(logBuf, 127, "%s %s %d not found", header->method, header->path, FORBIDDEN);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

		logBuf = (char*) malloc(128);
		snprintf(logBuf, 127, "path %s Unauthorised", path);
		free(path);
		errcode = 3;
		goto exit_error;
	}
	free(path);

	// check if is directory
	if (_stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFDIR) {
		size_t flen = strlen(fullpath) + strlen("index.html") + 4;
		path = (char*) malloc(flen);
		snprintf(path, flen-1, "%s\\index.html", fullpath);
		free(fullpath);
		fullpath = strdup(path);
		free(path);
	}

	// check if file is present
	if (_stat64(fullpath, &st) != 0 || !((st.st_mode & _S_IFMT) == _S_IFREG)) {
		logBuf = (char*) malloc(128);
		snprintf(logBuf, 127, "%s %s %d not found", header->method, header->path, NOT_FOUND);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

		logBuf = (char*) malloc(128);
		snprintf(logBuf, 127, "file: '%s' not found", fullpath);
		errcode = 2;
		goto exit_error;
	}

	logBuf = (char*) malloc(128);
	snprintf(logBuf, 127, "%s %s %d OK", header->method, header->path, OK);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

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
		logBuf = (char*) malloc(128);
		snprintf(logBuf, 127, "failed to open file");
		errcode = 1;
		goto exit_error;
	} else {
		char *resp = resp_header(OK, mime, NULL, st.st_size);
		sockWrite(info->sock, resp, strlen(resp), NULL);
		// 32 kb chunk
		size_t sent = 0, chunkSize = 1024 * 32;
		char* chunk = (char*) malloc(chunkSize);
		while (sent < st.st_size) {
			size_t r = ((st.st_size - sent) > chunkSize) ? chunkSize : st.st_size - sent;
			fread(chunk, 1, r, file);
			int snt = sockWrite(info->sock, chunk, r, &logBuf);
			if (snt < 0) {
				errcode = 4;
				break;
			}
			sent += snt;
			// set cursor to the sent bytes offset
			fseek(file, sent, SEEK_SET);
		}
		free(chunk);
		fclose(file);
		if (errcode != 0) goto exit_error;
	}

	logBuf = (char*) malloc(256);
	snprintf(logBuf, 256, "file: %s OK", fullpath);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

	free(fullpath);
	return 0;

exit_error:
	char *a = (char*) malloc(128 + 8);
	snprintf(a, 128 + 7, "%s ERR", logBuf);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, a));
	free(logBuf);
	if (errcode != 4) {
		int code = errcode == 2 ? NOT_FOUND :
							errcode == 3 ? FORBIDDEN :
							errcode == 5 ? BAD_REQUEST :
							SERVER_ERROR;
		char *e = interpretCode(code);
		char* resp = resp_header(code, MIME_plain, e, strlen(e));
		sockWrite(info->sock, resp, strlen(resp), NULL);	
	}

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

