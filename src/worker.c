#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ws2tcpip.h>

#include <ctype.h>
#include <errno.h>
#include <stdint.h>

#include <windows.h>

#include <defs.h>
#include <formatter.h>
#include <http_mime.h>

#include <worker.h>


int serveFile(worker_params_t* info, req_header_t* header, config_t* config);
static int parseU64(const char *str, uint64_t *out);

unsigned __stdcall worker(void* a) {
	worker_params_t* param = (worker_params_t*) a;
	SOCKET client = param->sock;
	config_t* config = param->config;
	// handle request
	int n;
	char reqBuf[1024] = {0};
	char logBuf[128] = {0};
	if ((n = recv(client, reqBuf, sizeof(reqBuf), 0)) <= 0) {
		if (n == 0) snprintf(logBuf, sizeof(logBuf)-1, "recv: client disconnected");
		else snprintf(logBuf, sizeof(logBuf)-1, "recv error code: %d", WSAGetLastError());
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
	} else {
		reqBuf[n] = '\0';

		// header parsing
		req_header_t* header = parseHeader(reqBuf);
		if (!header) {
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning("failed to interpret headers"));
			goto cleanup;
		}
#if NDEBUG != 1
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)formatHeader(header));
#endif

		if (strcasecmp(header->method, "GET") == 0) {
			serveFile(param, header, config);
		} else {
			snprintf(logBuf, sizeof(logBuf) - 1, "%s %s %s", param->ip, header->method, header->path);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning(logBuf));
			char* s = "Method not implemented";
			char* resp = resp_header(NOT_IMPLEMENTED, MIME_plain, s, strlen(s), config, "");
			if (resp) send(client, resp, strlen(resp), 0);
		}

		if (header) free(header);
	}

cleanup:
	InterlockedDecrement(param->threadCount);
	closesocket(client);
	free(param);
	return 0;
}

int serveFile(worker_params_t* info, req_header_t* header, config_t* config) {
	struct _stat64 st;
	char *fullpath = NULL, *ext = NULL, *mime = NULL, *resp = NULL;
	char options[512] = {0}, logBuf[256] = {0}; FILE *file = NULL;
	http_resp_code_t code = OK;
	size_t bufSize = sizeof(logBuf) - 1;
	uint64_t start, end;

	// decode url
	char* path = decodeUri(header->path);
	if (!path) {
		code = BAD_REQUEST;
		snprintf(logBuf, bufSize, "%s %s %d bad request", header->method, header->path, code);
		goto exit_error;
	}

	// check if forbidden
	fullpath = resolveSafePath(path, config);
	if (!fullpath) {
		code = FORBIDDEN;
		snprintf(logBuf, bufSize, "%s %s %d forbidden", header->method, header->path, code);
		goto exit_error;
	}

	// check if is directory
	if (_stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFDIR) {
		size_t flen = strlen(fullpath) + strlen("index.html") + 4;
		char p[flen];
		snprintf(p, flen-1, "%s\\index.html", fullpath);
		free(fullpath);
		fullpath = strdup(p);
	}

	// check if file is present
	if (_stat64(fullpath, &st) != 0 || !((st.st_mode & _S_IFMT) == _S_IFREG)) {
		code = NOT_FOUND;
		snprintf(logBuf, bufSize, "%s %s %d not found", header->method, header->path, code);
		goto exit_error;
	}

	// get mime type
	mime = getMime(fullpath);

	// handle not modified
	snprintf(options, sizeof(options), "Accept-Ranges: bytes\r\n");

	start = 0; end = st.st_size;
	// handle partial download
	if (header->range) {
		code = PARTIAL;
		const char* sep = "-";
		char *cont = strdup(header->range + strlen("bytes=")), *ctx;
		char *start_s = NULL, *stop_s = NULL;
		if (cont[0] != '-') {
			start_s = strtok_s(cont, sep, &ctx);
			stop_s = strtok_s(NULL, sep, &ctx);
		} else
			stop_s = strtok_s(cont, sep, &ctx);

		if (!start_s) {
			// handle partial from the end -100
			uint64_t range;
			end = st.st_size - 1;
			if (parseU64(stop_s, &range) != 0 || st.st_size == 0 || range == 0) code = OUT_OF_RANGE;
			else start = (range >= st.st_size) ? 0 : st.st_size - range;
		} else if (!stop_s) {
			// handle partial from the start 100-
			end = st.st_size - 1;
			if (parseU64(start_s, &start) != 0 || start >= st.st_size) code = OUT_OF_RANGE;
		} else {
			// handle valid ranges 10-20
			if (end >= st.st_size) end = st.st_size - 1;
			if (parseU64(start_s, &start) != 0 || parseU64(stop_s, &end) != 0 || start >= st.st_size || start > end) code = OUT_OF_RANGE;
		}

		if (code != PARTIAL) {
			// 416 error
			code = OUT_OF_RANGE;
			snprintf(logBuf, bufSize, "%s %s %d invalid range", header->method, header->path, code);
			goto exit_error;
		}

		// generate header options
		snprintf(options + strlen(options), sizeof(options) - strlen(options),
			"Content-Range: bytes %zu-%zu/%zu\r\n", start, end, st.st_size
		);
	}

	// log request
	snprintf(logBuf, bufSize, "%s %s %d %s", header->method, header->path, code,
		(code == OK) ? "ok" : "partial"
	);
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

	// serve file
	file = fopen(fullpath, "rb");
	if (!file) {
		code = SERVER_ERROR;
		snprintf(logBuf, bufSize, "%s %s %d server error (failed to open file)", header->method, header->path, code);
		goto exit_error;
	} else {
		// 32 kb chunk on heap, thread only get 1mb of stack
		uint64_t sent = 0, chunkSize = 1024 * 32;
		char* chunk = (char*) malloc(chunkSize);
		if (!chunk) {
			code = SERVER_ERROR;
			snprintf(logBuf, bufSize, "%s %s %d server error (malloc failed)", header->method, header->path, code);
		} else {
			uint64_t range = end - start;
			resp = resp_header(code, mime, NULL, range, config, options);
			send(info->sock, resp, strlen(resp), 0);

			while (sent < range) {
				// set cursor to the sent bytes offset
				_fseeki64(file, (__int64) start + sent, SEEK_SET);

				uint64_t r = ((range - sent) > chunkSize) ? chunkSize : range - sent;
				fread(chunk, 1, r, file);
				int snt = send(info->sock, chunk, r, 0);
				if (snt < 0) {
					code = -1;
					snprintf(logBuf, bufSize, "socket error: %d", WSAGetLastError());
					break;
				}
				sent += snt;
			}
			if (chunk) free(chunk);
		}
		fclose(file);
		if (code == -1 || code == SERVER_ERROR) goto exit_error;
	}

	if(fullpath) free(fullpath);
	if(path) free(path);
	return 0;

exit_error:
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

	if (code != -1) {
		char *e = interpretCode(code);
		if (code == OUT_OF_RANGE) snprintf(options, sizeof(options), "Content-Range: bytes */%zu\r\n", st.st_size);
		else snprintf(options, sizeof(options), "\0");
		resp = resp_header(code, MIME_plain, e, strlen(e), config, options);
		send(info->sock, resp, strlen(resp), 0);	
	}

	if(fullpath) free(fullpath);
	if(path) free(path);
	return code;
}

static int parseU64(const char *str, uint64_t *out) {
	if (!str || !isdigit((unsigned char)str[0])) return 1;
	errno = 0;
	char *endptr = NULL;
	unsigned long long val = strtoull(str, &endptr, 10);
	if (errno == ERANGE || *endptr != '\0') return 1;
	*out = (uint64_t) val;
	return 0;
}

char* logRequest(worker_params_t* info, char buf[]) {
	size_t len = strlen(buf) + 31;
	char log[len + 1];
	snprintf(log, len, "(poll:%d) %d#%s %s", *info->threadCount, info->id, info->ip, buf);
	return logInfo(log);
}
