#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ws2tcpip.h>

#include <ctype.h>
#include <errno.h>
#include <stdint.h>

#include <locale.h>
#include <time.h>

#include <windows.h>

#include <defs.h>
#include <formatter.h>
#include <http_mime.h>

#include <worker.h>

#ifndef _UCRT
#error "This source requires the windows UCRT runtime (compile with MSYS2 ucrt64 or MSVC)"
#endif


static char* supportedMethod[] = {
	"GET", "HEAD", "OPTIONS", "POST"
};

int serveFile(worker_params_t* info, req_header_t* header, config_t* config);
static int parseU64(const char *str, uint64_t *out);
int gmt2time64(const char *str, __time64_t *tout);
file_validator_t genValidator(struct _stat64 st);

unsigned __stdcall worker(void* a) {
	worker_params_t* param = (worker_params_t*) a;
	SOCKET client = param->sock;
	config_t* config = param->config;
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

		if (strcasecmp(header->method, "OPTIONS") == 0 && strcasecmp(header->path, "*") == 0) {
			code = NO_CONTENT;
			snprintf(logBuf, sizeof(logBuf)-1, "%s %s %d no content", header->method, header->path, code);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(param, logBuf));

			char options[128] = {0};
			snprintf(options, sizeof(options)-1, "Allow: ");
			for (int i=0; i<(sizeof(supportedMethod)/sizeof(supportedMethod[0])); i++)
				snprintf(options+strlen(options), sizeof(options)-strlen(options)-1, "%s%s", (i!=0) ? ", " : "", supportedMethod[i]);

			snprintf(options+strlen(options), sizeof(options)-strlen(options)-1, "\r\nContent-Length: 0\r\n");
			resp = resp_header(code, NULL, NULL, 0, NULL, options);
			if (resp) send(client, resp, strlen(resp), 0);
		} else if (strcasecmp(header->method, "GET") == 0 ||
							strcasecmp(header->method, "HEAD") == 0 ||
							strcasecmp(header->method, "OPTIONS") == 0) {
			serveFile(param, header, config);
		} else {
			code = METHOD_NOT_ALLOWED;
			snprintf(logBuf, sizeof(logBuf)-1, "%s %s %d method not allowed", header->method, header->path, code);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(param, logBuf));

			char* s = "Method not allowed";
			resp = resp_header(code, MIME_plain, s, strlen(s), config, "");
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
	char options[1024] = {0}, logBuf[256] = {0}; FILE *file = NULL;
	http_resp_code_t code = OK; file_validator_t validator;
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

	// handle OPTIONS
	if (strcasecmp(header->method, "OPTIONS") == 0) {
		code = NO_CONTENT;
		snprintf(options, sizeof(options)-1,
			"Allow: GET, HEAD, OPTIONS\r\n"
			"Content-Length: 0\r\n"
		);
		snprintf(logBuf, bufSize, "%s %s %d no content", header->method, header->path, code);
		if (header->origin && header->ACRMethod && header->ACRHeaders) {
			snprintf(options+strlen(options), sizeof(options)-strlen(options)-1,
				"Access-Control-Allow-Origin: *\r\n"
				"Access-Control-Allow-Methods: GET, HEAD, OPTIONS\r\n"
				"Access-Control-Allow-Headers: If-None-Match, If-Modified-Since, Content-Type\r\n"
				"Access-Control-Max-Age: 86400\r\n"
			);
			snprintf(logBuf+strlen(logBuf), bufSize-strlen(logBuf)-1, " (origin>%s)", header->origin);
		}
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

		resp = resp_header(code, NULL, NULL, 0, NULL, options);
		send(info->sock, resp, strlen(resp), 0);
		goto exit_clean;
	}

	// get mime type
	mime = getMime(fullpath);

	// handle not modified
	validator = genValidator(st);
	if (header->ifNoneMatch) {
		// handle If-None-Match: * and If-None-Match: "69480110-1400"
		if (strncmp(header->ifNoneMatch, validator.etag, strlen(validator.etag)) == 0 || strncmp(header->ifNoneMatch, "*", strlen("*")) == 0)
			code = NOT_MODIFIED;
		else if (strstr(header->ifNoneMatch, "W/")) {
			// handle If-None-Match: "old-etag-111", W/"69480110-1400"
			char* etag = strchr(header->ifNoneMatch, '/');
			if (etag) {
				etag++;
				if (strncmp(etag, validator.etag, strlen(validator.etag)) == 0)
					code = NOT_MODIFIED;
			}
		}
	} else if (header->ifModifiedSince) {
		// handle If-Modified-Since: Mon, 21 Dec 2026 12:30:00 GMT
		__time64_t clientMtime;
		if (gmt2time64(header->ifModifiedSince, &clientMtime) == 0 && clientMtime >= st.st_mtime) code = NOT_MODIFIED;
	}

	if (code == NOT_MODIFIED) {
		snprintf(options, sizeof(options),
			"ETag: %s\r\n"
			"Last-Modified: %s\r\n",
			validator.etag, validator.last_mod
		);
		resp = resp_header(code, NULL, NULL, 0, NULL, options);
		send(info->sock, resp, strlen(resp), 0);

		snprintf(logBuf, bufSize, "%s %s %d not modified", header->method, header->path, code);
		PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));
		goto exit_clean;
	}

	// enter default header options
	snprintf(options, sizeof(options),
		"ETag: %s\r\n"
		"Last-Modified: %s\r\n"
		"Accept-Ranges: bytes\r\n",
		validator.etag, validator.last_mod
	);
	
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

	// handle HEAD before opening the file
	if (strcasecmp(header->method, "HEAD") == 0) {
		uint64_t range = end - start;
		resp = resp_header(code, mime, NULL, range, config, options);
		send(info->sock, resp, strlen(resp), 0);
		goto exit_clean;
	}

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

exit_clean:
	if(fullpath) free(fullpath);
	if(path) free(path);
	if(resp) free(resp);
	return code;

exit_error:
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

	if (code != -1) {
		char *e = (strcasecmp(header->method, "HEAD") == 0) ? "\0" : interpretCode(code);
		if (code == OUT_OF_RANGE) snprintf(options, sizeof(options), "Content-Range: bytes */%zu\r\n", st.st_size);
		else snprintf(options, sizeof(options), "\0");
		resp = resp_header(code, MIME_plain, e, strlen(e), config, options);
		send(info->sock, resp, strlen(resp), 0);	
	}

	if(fullpath) free(fullpath);
	if(path) free(path);
	if(resp) free(resp);
	return code;
}

file_validator_t genValidator(struct _stat64 st) {
	// only created once when this function is ran else reuse the existing
	static _locale_t c_loc = NULL;
	if (!c_loc) c_loc = _create_locale(LC_TIME, "C");
	file_validator_t fvalid;
	struct tm gmt;
	// _strftime_l requires mingw-w64-ucrt-x86_64-gcc to link
	if (_gmtime64_s(&gmt, &st.st_mtime) != 0 ||
		_strftime_l(fvalid.last_mod, sizeof(fvalid.last_mod), "%a, %d %b %Y %H:%M:%S GMT", &gmt, c_loc) == 0) {
		fvalid.last_mod[0] = '\0';
	}
	snprintf(fvalid.etag, sizeof(fvalid.etag), "\"%llx-%llx\"", 
		(unsigned long long) st.st_mtime, (unsigned long long) st.st_size
	);
	return fvalid;
}

int gmt2time64(const char *str, __time64_t *tout) {
	if (!str || !tout) return 1;
	char wkday[4], monStr[4], tz[4];
	int day, year, hour, min, sec;

	// Parses "Mon, 21 Dec 2026 12:30:00 GMT"
	if (sscanf(str, "%3s, %2d %3s %4d %2d:%2d:%2d %3s",
		wkday, &day, monStr, &year, &hour, &min, &sec, tz) != 8)
		return 1;

	// year cannot be less that epoch 0
	if (strcmp(tz, "GMT") != 0 || year < 1970) return 1;

	static const char *MONTHS[] = {
		"Jan", "Feb", "Mar", "Apr", "May", "Jun",
		"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
	};
	int mon = -1;
	for (int i=0; i<12; i++) {
		if (strcmp(monStr, MONTHS[i]) == 0) {
			mon = i; break;
		}
	}
	if (mon < 0) return 1;
	
	struct tm t = {
		.tm_mday  = day,
		.tm_mon   = mon,
		.tm_year	= year - 1900,
		.tm_hour	= hour,
		.tm_min		= min,
		.tm_sec		= sec
	};

	__time64_t parsed = _mkgmtime64(&t);
	if (parsed == -1) return 1;
	*tout = parsed;
	return 0;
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
