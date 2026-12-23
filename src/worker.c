#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ws2tcpip.h>

#include <stdint.h>

#include <locale.h>
#include <time.h>

#include <ctype.h>
#include <stddef.h>
#include <errno.h>

#include <windows.h>

#include <defs.h>
#include <formatter.h>
#include <http_mime.h>

#include <worker.h>

#ifndef _UCRT
#error "This source requires the windows UCRT runtime (compile with MSYS2 ucrt64 or MSVC)"
#endif


static char* supportedMethod[] = {
	"GET", "HEAD", "OPTIONS", "PUT"
};

int server(const worker_params_t* info, const req_header_t* header, const config_t* config);
int putAllowed(const config_t* config, const char* target);
int validFilename(const char* fname);
int gmt2time64(const char *str, __time64_t *tout);
file_validator_t genValidator(struct __stat64 st);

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

		if (strcasecmp(header->method, "OPTIONS") == 0 && strcasecmp(header->path, "*") == 0) {
			code = NO_CONTENT;
			snprintf(logBuf, sizeof(logBuf)-1, "%s %s %d no content", header->method, header->path, code);
			PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(param, logBuf));

			char options[128] = {0};
			snprintf(options, sizeof(options)-1, "Allow: ");
			for (size_t i=0; i<(sizeof(supportedMethod)/sizeof(supportedMethod[0])); i++)
				snprintf(options+strlen(options), sizeof(options)-strlen(options)-1, "%s%s", (i!=0) ? ", " : "", supportedMethod[i]);

			snprintf(options+strlen(options), sizeof(options)-strlen(options)-1, "\r\nContent-Length: 0\r\n");
			resp = resp_header(code, NULL, NULL, 0, NULL, options);
			if (resp) send(client, resp, strlen(resp), 0);
		} else if (strcasecmp(header->method, "GET")  == 0 || strcasecmp(header->method, "HEAD")  == 0 ||
							strcasecmp(header->method, "PUT")   == 0 ||	strcasecmp(header->method, "OPTIONS") == 0) {
			server(param, header, config);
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

int server(const worker_params_t* info, const req_header_t* header, const config_t* config) {
	struct __stat64 st;
	char *fullpath = NULL, *resp = NULL;
  const char *error = NULL, *mime = NULL;
	char options[1024] = {'\0'}, logBuf[256] = {0}; FILE *file = NULL;
	http_resp_code_t code = OK; file_validator_t validator;
	size_t bufSize = sizeof(logBuf) - 1;
	uint64_t fsize, start, end;

  char allowedMethods[64] = {0};
  for (size_t i=0; i<(sizeof(supportedMethod)/sizeof(supportedMethod[0])); i++) {
    size_t len = strlen(allowedMethods);
    snprintf(allowedMethods+len, sizeof(allowedMethods)-len-1, "%s%s", (i != 0) ? ", " : "", supportedMethod[i]);
  }

	// decode url
	char* path = decodeUri(header->path);
	if (!path) {
		code = BAD_REQUEST;
		snprintf(logBuf, bufSize, "%s %s %d bad request", header->method, header->path, code);
		goto exit_error;
	}

  // handle put
	if (strcasecmp(header->method, "PUT") == 0) {
    if (putAllowed(config, path) == 0) {
      // file name validation
      code = BAD_REQUEST;
      error = "Bad Request: filename required";
    } else if (path[strlen(path)-1] == '/') {
      // trailing slashes on put validation
      code = BAD_REQUEST;
      error = "Bad Request: trailing slash in PUT";
    } else if (!(fullpath = resolveSafePath(path, config)) || validFilename(path) != 0) {
      code = BAD_REQUEST;
      error = "Bad Request: invalid filename";
    }

    if (code == BAD_REQUEST) {
      snprintf(options, sizeof(options)-1, "Connection: close\r\n");
      snprintf(logBuf, bufSize, "%s %s %d bad request ('%s')", header->method, header->path, code, error);
      goto exit_error;
    }

    char* route = strdup(path);
    char* secondSlash = strchr(route+1, '/');
    if (secondSlash) secondSlash[0] = '\0';

    int allowed = putAllowed(config, route);
    if (route) free(route);
    // check if allowed
    if (allowed != 0)  {
      code = METHOD_NOT_ALLOWED;
      allowedMethods[0] = '\0';
      for (size_t i=0; i<(sizeof(supportedMethod)/sizeof(supportedMethod[0])); i++) {
        size_t len = strlen(allowedMethods);
        if (strcmp(supportedMethod[i], "PUT") != 0)
          snprintf(allowedMethods+len, sizeof(allowedMethods)-len-1, "%s%s", (i != 0) ? ", " : "", supportedMethod[i]);
      }
      snprintf(options, sizeof(options)-1,
        "Allow: %s\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n", allowedMethods
      );
      snprintf(logBuf, bufSize, "%s %s %d method not allowed", header->method, header->path, code);
      goto exit_error;
    }

    char* folderpath = strdup(fullpath);
    char* lastSlash = strrchr(folderpath, '\\');
    lastSlash[0] = '\0';
    if (!(folderpath && _stat64(folderpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFDIR)) { // check if for folder exists
      code = CONFLICT;
      error = "Conflict: parent path missing";
    } else if (_stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFDIR) { // check if target exists and is a directory
      code = CONFLICT;
      error = "Conflict: target is a directory";
    }
    if (folderpath) free(folderpath);

    if (code == CONFLICT) {
      snprintf(options, sizeof(options)-1, "Connection: close\r\n");
      snprintf(logBuf, bufSize, "%s %s %d conflict ('%s')", header->method, header->path, code, error);
      goto exit_error;
    }

    // missing content length
    uint64_t contentLength;
    if (!header->contentLength) {
      code = LENGTH_REQUIRED;
      error = "Length Required";
      snprintf(options, sizeof(options)-1, "Connection: close\r\n");
      snprintf(logBuf, bufSize, "%s %s %d length required", header->method, header->path, code);
      goto exit_error;
    } else if (parseU64(header->contentLength, &contentLength) != 0 || contentLength > config->maxUploadSize) { // too large content
      code = CONTENT_TOO_LARGE;
      error = "Content Too Large";
      snprintf(options, sizeof(options)-1, "Connection: close\r\n");
      snprintf(logBuf, bufSize, "%s %s %d content too large", header->method, header->path, code);
      goto exit_error;
    }

    // match precondition
    if (header->ifNoneMatch && strcmp(header->ifNoneMatch, "*") == 0 &&
        _stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFREG) {
      code = PRECONDITION_FAILED;
      error = "Precondition Failed";
      snprintf(options, sizeof(options)-1, "Connection: close\r\n");
      snprintf(logBuf, bufSize, "%s %s %d precondition failed", header->method, header->path, code);
      goto exit_error;
    }

    // update if file exists
    if (_stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFREG) {
      // file is gonna be modified
      code = NO_CONTENT;
    } else {
      code = CREATED;
      snprintf(options, sizeof(options)-1, "Location: %s\r\n", path);
    }

    // open file for writing
    errno = 0;
    FILE *target = fopen(fullpath, "wb");
    if (!target) {
permission_issues:
      // handle file permission failures
      if (errno == EACCES || errno == ERROR_SHARING_VIOLATION || errno == ERROR_ACCESS_DENIED) {
        code = FORBIDDEN;
        error = "Forbidden: target locked";
        snprintf(logBuf, bufSize, "%s %s %d target file locked", header->method, header->path, code);
      } else {
        code = SERVER_ERROR;
        snprintf(logBuf, bufSize, "%s %s %d failed to open file", header->method, header->path, code);
      }
      snprintf(options, sizeof(options)-1, "Connection: close\r\n");
      goto exit_error;
    } else {
      // tmp file for write
      char tmpFile[MAX_PATH] = {0};
      snprintf(tmpFile, sizeof(tmpFile)-1, "%s.tmp.%lu.%lu", fullpath,
          (unsigned long) GetCurrentThreadId(), 
          (unsigned long) InterlockedIncrement(info->g_tmp_seq)
      );
      fclose(target);

      int err = 0;
      uint64_t written = 0;
      target = fopen(tmpFile, "wb");
      if (!target) {
        err = 1;
        code = SERVER_ERROR;
        snprintf(logBuf, bufSize, "%s %s %d failed to create temp file", header->method, header->path, code);
      } else {
        if (header->partialDataLen > 0 && 
            fwrite(header->partialData, 1, header->partialDataLen, target) != (size_t) header->partialDataLen) err = 1;
        else written += header->partialDataLen;
      }

      if (err == 0) {
        ssize_t n;
        uint64_t chunkSize = 1024 * 32; // use 32kb
        char* chunk = (char*) malloc(chunkSize);
        if (!chunk) {
          err = 1;
          code = SERVER_ERROR;
          snprintf(logBuf, bufSize, "%s %s %d chunk malloc failed", header->method, header->path, code);
        } else {
          while (written < contentLength) {
            uint64_t r = ((contentLength - written) > chunkSize) ? chunkSize : contentLength - written;
            if ((n = recv(info->sock, chunk, r, 0)) <= 0) {
              if (n < 0) {
                code = CLIENT_ERROR;
                snprintf(logBuf, bufSize, "socket error: %d", WSAGetLastError());
              }
              err = 1; break;
            }
            if (fwrite(chunk, 1, n, target) != (size_t) n) {
              err = 1; break;
            }
            written += n;
          }
          free(chunk);
        }
      }
      if (fflush(target) != 0) err = 1;
      fclose(target);

      // move file
      if (!MoveFileExA(tmpFile, fullpath, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(tmpFile);
        goto permission_issues;
      }

      if (err == 0) {
        _stat64(fullpath, &st);
        validator = genValidator(st);
        snprintf(options+strlen(options), sizeof(options),
          "ETag: %s\r\n"
          "Last-Modified: %s\r\n",
          validator.etag, validator.last_mod
        );
        const char* s = interpretCode(code);
        resp = resp_header(code, MIME_plain, s, strlen(s), config, options);
        send(info->sock, resp, strlen(resp), 0);

        snprintf(logBuf, bufSize, "%s %s %d %s", header->method, header->path, code, s);
        PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));
        goto exit_clean;
      } else if (code == CLIENT_ERROR || code == SERVER_ERROR) {
        goto exit_error;
      } else {
        // handle file write issues
        if (errno == ENOSPC) {
          code = INSUFFICIENT_STORAGE;
          error = "Insufficient Storage";
        } else {
          code = SERVER_ERROR;
          error = "Incomplete Write";
        }
        snprintf(logBuf, bufSize, "%s %s %d %s", header->method, header->path, code, error);
        snprintf(options, sizeof(options)-1, "Connection: close\r\n");
        goto exit_error;
      }
    }
  }

	// check if authorised
	fullpath = resolveSafePath(path, config);
	if (!fullpath) {
		code = UNAUTHORISED;
		snprintf(logBuf, bufSize, "%s %s %d Unauthorized", header->method, header->path, code);
		goto exit_error;
	}

	// handle get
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
			"Allow: %s\r\n"
			"Content-Length: 0\r\n", allowedMethods
		);
		snprintf(logBuf, bufSize, "%s %s %d no content", header->method, header->path, code);
		if (header->origin && header->ACRMethod && header->ACRHeaders) {
			snprintf(options+strlen(options), sizeof(options)-strlen(options)-1,
				"Access-Control-Allow-Origin: *\r\n"
				"Access-Control-Allow-Methods: %s\r\n"
				"Access-Control-Allow-Headers: If-None-Match, If-Modified-Since, Content-Type\r\n"
				"Access-Control-Max-Age: 86400\r\n", allowedMethods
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
	fsize = (uint64_t) st.st_size;

	// handle not modified
	validator = genValidator(st);
	if (header->ifNoneMatch) {
		// handle If-None-Match: * and If-None-Match: "69480110-1400"
		if (strcmp(header->ifNoneMatch, validator.etag) == 0 || strcmp(header->ifNoneMatch, "*") == 0)
			code = NOT_MODIFIED;
		else if (strstr(header->ifNoneMatch, "W/")) {
			// handle If-None-Match: "old-etag-111", W/"69480110-1400"
			char* etag = strchr(header->ifNoneMatch, '/');
			if (etag) {
				etag++;
				if (strcmp(etag, validator.etag) == 0)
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
	
	start = 0; end = fsize;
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
			end = fsize - 1;
			if (parseU64(stop_s, &range) != 0 || fsize == 0 || range == 0) code = OUT_OF_RANGE;
			else start = (range >= fsize) ? 0 : fsize - range;
		} else if (!stop_s) {
			// handle partial from the start 100-
			end = fsize - 1;
			if (parseU64(start_s, &start) != 0 || start >= fsize) code = OUT_OF_RANGE;
		} else {
			// handle valid ranges 10-20
			if (end >= fsize) end = fsize - 1;
			if (parseU64(start_s, &start) != 0 || parseU64(stop_s, &end) != 0 || start >= fsize || start > end) code = OUT_OF_RANGE;
		}

		if (code != PARTIAL) {
			// 416 error
			code = OUT_OF_RANGE;
      snprintf(options, sizeof(options)-1, "Content-Range: bytes */%zu\r\n", fsize);
			snprintf(logBuf, bufSize, "%s %s %d invalid range", header->method, header->path, code);
			goto exit_error;
		}

		// generate header options
		snprintf(options + strlen(options), sizeof(options) - strlen(options),
			"Content-Range: bytes %zu-%zu/%zu\r\n", start, end, fsize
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
					code = CLIENT_ERROR;
					snprintf(logBuf, bufSize, "socket error: %d", WSAGetLastError());
					break;
				}
				sent += snt;
			}
			if (chunk) free(chunk);
		}
		fclose(file);
		if (code == CLIENT_ERROR || code == SERVER_ERROR) goto exit_error;
	}

exit_clean:
	if (fullpath) free(fullpath);
	if (path) free(path);
	if (resp) free(resp);
	return code;

exit_error:
	PostMessageA(config->hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logRequest(info, logBuf));

	if (code != CLIENT_ERROR) {
    if (!error)
      error = (strcasecmp(header->method, "HEAD") == 0) ? "" : interpretCode(code);
		resp = resp_header(code, MIME_plain, error, strlen(error), config, options);
		send(info->sock, resp, strlen(resp), 0);	
	}

	if (fullpath) free(fullpath);
	if (path) free(path);
	if (resp) free(resp);
	return code;
}

int putAllowed(const config_t* config, const char* target) {
  if (!target) return 1;
  char* routes = strdup(config->uploadRoutes);
  char* route = strrchr(routes, ',');
  // loops over /media,/uploads,/data kinda of structure and return 0 on match with target
  while (route) {
    route++;
    if (strcmp(route, target) == 0) goto allowed;
    route[-1] = '\0';
    route = strrchr(routes, ',');
  }
  route = routes;
  if (strcmp(route, target) == 0) goto allowed;

  if (routes) free(routes);
  return 1;

allowed:
  if (routes) free(routes);
  return 0;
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

int validFilename(const char* fname) {
  // 1. Reject NULL or empty strings
  if (!fname || fname[0] == '\0') return 1;
  size_t len = strlen(fname);

  // 2. Reject trailing spaces or periods (invalid in Windows/NTFS)
  if (fname[len - 1] == ' ' || fname[len - 1] == '.') return 1;

  // 3. Reject illegal NTFS characters (< > : " / \ | ? *) and ASCII control chars (0-31)
  const char* illegal = "<>:\"\\|?*";
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)fname[i];
    if (c < 32 || strchr(illegal, c) != NULL) return 1;
  }

  // 4. Extract base name before the first dot (e.g., "nul.txt" -> "nul")
  // Windows treats reserved names with extensions as invalid device names too
  size_t base_len = 0;
  while (base_len < len && fname[base_len] != '.') base_len++;

  // 5. Reject reserved DOS device names (case-insensitive)
  // CON, PRN, AUX, NUL, COM1-COM9, LPT1-LPT9
  if (base_len == 3) {
    if (_strnicmp(fname, "CON", 3) == 0 ||
        _strnicmp(fname, "PRN", 3) == 0 ||
        _strnicmp(fname, "AUX", 3) == 0 ||
        _strnicmp(fname, "NUL", 3) == 0) {
        return 1;
    }
  } else if (base_len == 4) {
    if ((_strnicmp(fname, "COM", 3) == 0 || _strnicmp(fname, "LPT", 3) == 0) &&
      (fname[3] >= '1' && fname[3] <= '9')) return 1;
  }
  return 0; // Valid filename
}


char* logRequest(const worker_params_t* info, const char buf[]) {
	size_t len = strlen(buf) + 31;
	char log[len + 1];
	snprintf(log, len, "(poll:%ld) %d#%s %s", *info->threadCount, info->id, info->ip, buf);
	return logInfo(log);
}
