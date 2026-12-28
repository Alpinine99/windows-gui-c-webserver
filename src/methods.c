#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>

#include <ctype.h>
#include <stddef.h>
#include <errno.h>

#include <locale.h>
#include <time.h>

#include <methods.h>
#include <res-req.h>
#include <windows.h>

#ifndef _UCRT
#error "This source requires the windows UCRT runtime (compile with MSYS2 ucrt64 or MSVC)"
#endif


int validFilename(const char* fname);
int putAllowed(const config_t* config, const char* target);
void getTempFile(const char *fullpath, const worker_params_t* info, char *out);
http_resp_code_t writeFile2Socket(SOCKET client, const char* header, const char* fullpath, uint64_t start, uint64_t end);
http_resp_code_t readFile2Disk(SOCKET client, const req_header_t* header, const char* tmpFile, uint64_t start, uint64_t contentLength);


http_resp_code_t httpHeadOptGet(const worker_params_t* info, const req_header_t* header, const config_t* config) {
	// decode url
  int connHandled = 0;
  http_resp_code_t code = OK;
  char options[512] = {'\0'};
	char *fullpath = NULL, *path = NULL;
  char *decoded = decodeUri(header->path);
	if (!decoded) {
		code = BAD_REQUEST;
		goto __return_get;
	}
  path = resolveRoute(decoded);
  free(decoded);

	// check if authorised
	fullpath = resolveSafePath(path, config);
	if (!fullpath) {
		code = UNAUTHORISED;
		goto __return_get;
	}

	// handle get
	struct __stat64 st;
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
	}

  // handle options
  if (strcasecmp(header->method, "OPTIONS") == 0) {
    char *methods, *route = header->path;
    char *secSlash = strchr(route+1, '/');
    if (secSlash) *secSlash = '\0';

    if (code == NOT_FOUND && putAllowed(config, route) != 0) goto __return_get;
    code = NO_CONTENT;

    allowedMethods(config, header->path, &methods);
    snprintf(options, sizeof(options)-1, "Allow: %s\r\nContent-Length: 0\r\n", methods);
    if (header->origin && header->ACRMethod && header->ACRHeaders) {
      snprintf(options+strlen(options), sizeof(options)-strlen(options)-1,
        "Access-Control-Allow-Origin: *\r\nAccess-Control-Allow-Methods: %s\r\n"
        "Access-Control-Allow-Headers: If-None-Match, If-Modified-Since, Content-Type\r\n"
        "Access-Control-Max-Age: 86400\r\n", methods
      );
    }
    if (methods) free(methods);
    goto __return_get;
  }
  if (code == NOT_FOUND) goto __return_get;

	// handle not modified
	file_validator_t validator = genValidator(st);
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
		snprintf(options, sizeof(options)-1,
			"ETag: %s\r\n"
			"Last-Modified: %s\r\n",
			validator.etag, validator.last_mod
		);
		goto __return_get;
	}

	// enter default header options
	snprintf(options, sizeof(options)-1,
		"ETag: %s\r\n"
		"Last-Modified: %s\r\n"
		"Accept-Ranges: bytes\r\n",
		validator.etag, validator.last_mod
	);
	
  uint64_t fsize = (uint64_t) st.st_size;
	uint64_t start = 0; uint64_t end = fsize;
	// handle partial download
	if (header->range) {
    if (!strchr(header->range, '-') || strncmp(header->range, "bytes=", strlen("bytes=")) != 0) {
      code = BAD_REQUEST;
      goto __return_get;
    }

		code = PARTIAL;
		char *cont = strdup(header->range + strlen("bytes=")), *ctx;
		char *start_s = NULL, *stop_s = NULL;
		if (cont[0] != '-') {
			start_s = strtok_s(cont, "-", &ctx);
			stop_s = strtok_s(NULL, "-", &ctx);
		} else
			stop_s = strtok_s(cont, "-", &ctx);

    int ignore = 0;
		if (!start_s) {
			// handle partial from the end -100
			uint64_t n;
			if (parseU64(stop_s, &n) != 0) ignore = 1;
			else if (n == 0 || fsize == 0) code = OUT_OF_RANGE;
      else start = (n >= fsize) ? 0 : fsize - n;
		} else if (!stop_s) {
			// handle partial from the start 100-
			if (parseU64(start_s, &start) != 0) ignore = 1;
      else if (start >= fsize) code = OUT_OF_RANGE;
		} else {
			// handle valid ranges 10-20
      uint64_t last = 0;
			if (parseU64(start_s, &start) != 0 || parseU64(stop_s, &last) != 0 || start > last) ignore = 1;
      else if (start >= fsize) code = OUT_OF_RANGE;
      else end = (last >= fsize) ? fsize : last + 1;
		}
    free(cont);

    if (ignore) { // ignore invalid headers
      code = OK; start = 0; end = fsize;
    } else if (code != PARTIAL) { // 416 error
      snprintf(options, sizeof(options)-1, "Content-Range: bytes */%zu\r\n", fsize);
			goto __return_get;
		} else {  // generate header options
      snprintf(options+strlen(options), sizeof(options)-strlen(options),
        "Content-Range: bytes %zu-%zu/%zu\r\n", start, end - 1, fsize
      );
    }
	}

  const char *mime = getMime(fullpath);
  if (strcasecmp(header->method, "HEAD") == 0) {
    httpReply(info, code, mime, NULL, end-start, options);
    connHandled = 1;
  } else {
    char *resp = resp_header(code, mime, NULL, end - start, config, options);
    http_resp_code_t rcode = writeFile2Socket(info->sock, resp, fullpath, start, end);
    if (rcode == OK) connHandled = 1;
    else code = rcode;
    if (resp) free(resp);
  }

__return_get:
	if (code != CLIENT_ERROR && connHandled == 0) {
    const char* status = (strcasecmp(header->method, "HEAD") == 0 || code == NO_CONTENT) ? NULL : interpretCode(code);
    httpReply(info, code, MIME_plain, status, status ? strlen(status) : 0, options);
	}
	if (fullpath) free(fullpath);
	if (path) free(path);
  return code;
}

http_resp_code_t httpDelete(const worker_params_t* info, const req_header_t* header, const config_t* config) {
  const char *status = NULL;
  char options[256] = {'\0'};
  http_resp_code_t code = NO_CONTENT;

  char *fullpath = NULL, *path = NULL;
  char *decoded = decodeUri(header->path);
  if (!decoded) {
    code = BAD_REQUEST;
  } else if (decoded[strlen(decoded)-1] == '/') {
    // trailing slashes on put validation
    code = BAD_REQUEST;
    status = "Bad Request: trailing slash in DELETE";
  } else if (!(fullpath = resolveSafePath(decoded, config))) {
    code = BAD_REQUEST;
    status = "Bad Request: invalid filename";
  }
  if (code == BAD_REQUEST) {
    if (decoded) free(decoded);
    goto __return_del;
  }
  path = resolveRoute(decoded);
  if (decoded) free(decoded);

  if (!path) {
    code = METHOD_NOT_ALLOWED;
  } else {
    char* route = strdup(path);
    char* secondSlash = strchr(route+1, '/');
    if (secondSlash) secondSlash[0] = '\0';
    if (putAllowed(config, route) != 0)
      code = METHOD_NOT_ALLOWED;
    if (route) free(route);
  }

  // check if allowed
  if (code == METHOD_NOT_ALLOWED)  {
    char *methods;
    allowedMethods(config, path, &methods);
    snprintf(options, sizeof(options)-1, "Allow: %s\r\n", methods);
    free(methods);
    goto __return_del;
  }

  // check if exists
  struct __stat64 st;
  if (_stat64(fullpath, &st) != 0) {
    // file doesn't exist
    code = NOT_FOUND;
  } else if ((st.st_mode & _S_IFMT) == _S_IFDIR) {
    // file is a directory
    code = CONFLICT;
    status = "Conflict: target is a directory";
  } else {
    // If-None-Match
    if (header->ifNoneMatch) {
      if (strcmp(header->ifNoneMatch, "*") != 0) {
        file_validator_t validator = genValidator(st);
        if (strcmp(header->ifNoneMatch, validator.etag) == 0) {
          code = PRECONDITION_FAILED;
          goto __return_del;
        }
      }
    }

    // safe to delete
    if (!DeleteFileA(fullpath)) {
      DWORD err = GetLastError();
      if (err == ERROR_SHARING_VIOLATION || err == ERROR_ACCESS_DENIED) {
        code = FORBIDDEN;
        status = "Forbidden: target locked";
      } else code = SERVER_ERROR;
    }
  }

__return_del:
  if (!status) status = interpretCode(code);
  httpReply(info, code, MIME_plain, status, strlen(status), options);

	if (fullpath) free(fullpath);
	if (path) free(path);
  return code;
}

http_resp_code_t httpPatPut(const worker_params_t* info, const req_header_t* header, const config_t* config) {
  const char *status = NULL;
  char options[512] = {'\0'};
  http_resp_code_t code = NO_CONTENT;

  char *fullpath = NULL, *path = NULL;
  char *decoded = decodeUri(header->path);
  if (!decoded) {
    code = BAD_REQUEST;
  } else if (putAllowed(config, decoded) == 0) {
    // file name validation
    code = BAD_REQUEST;
    status = "Bad Request: filename required";
  } else if (decoded[strlen(decoded)-1] == '/') {
    // trailing slashes on put validation
    code = BAD_REQUEST;
    status = "Bad Request: trailing slash";
  } else if (!(fullpath = resolveSafePath(decoded, config)) || validFilename(decoded) != 0) {
    code = BAD_REQUEST;
    status = "Bad Request: invalid filename";
  }
  if (code == BAD_REQUEST) {
    if (decoded) free(decoded);
    goto __return_put;
  }
  path = resolveRoute(decoded);
  if (decoded) free(decoded);

  if (!path) {
    code = METHOD_NOT_ALLOWED;
  } else {
    char* route = strdup(path);
    char* secondSlash = strchr(route+1, '/');
    if (secondSlash) secondSlash[0] = '\0';

    if (putAllowed(config, route) != 0)
      code = METHOD_NOT_ALLOWED;
    if (route) free(route);
  }

  // check if allowed
  if (code == METHOD_NOT_ALLOWED)  {
    char *methods;
    allowedMethods(config, path, &methods);
    snprintf(options, sizeof(options)-1, "Allow: %s\r\n", methods);
    free(methods);
    goto __return_put;
  }

  // tmp file
  char tmp[MAX_PATH] = {0};
  getTempFile(fullpath, info, tmp);

  // handle patch
  struct __stat64 st = {0};
  uint64_t contentLength = 0, start = 0;
  if (stricmp(header->method, "PATCH") == 0) {
    if (_stat64(fullpath, &st) != 0 || !((st.st_mode & _S_IFMT) == _S_IFREG)) {
      code = NOT_FOUND;
      goto __return_put;
    }
    // handle ifNoneMatch
    if (header->ifNoneMatch) {
      file_validator_t validator = genValidator(st);
      if (strcmp(header->ifNoneMatch, "*") == 0 || strcmp(header->ifNoneMatch, validator.etag) == 0) {
        code = PRECONDITION_FAILED;
        goto __return_put;
      }
    }
    if (!header->contentType || stricmp(header->contentType, MIME_octet) != 0) {
      code = UNSUPPORTED_MEDIA;
      snprintf(options, sizeof(options)-1, "Accept-Patch: " MIME_octet "\r\n");
      goto __return_put;
    }
    if (!header->contentRange || !header->contentLength) {
      code = BAD_REQUEST;
      status = "Content-Range & Content-Length required";
      goto __return_put;
    }
    if (parseU64(header->contentLength, &contentLength) != 0) {
      code = BAD_REQUEST;
      status = "invalid Content-Length";
      goto __return_put;
    }
    // parse 'bytes 0-4/11'
    if (!strchr(header->contentRange, '-') ||
        !strchr(header->contentRange, '/') ||
        strncmp(header->contentRange, "bytes ", strlen("bytes ")) != 0) {
      status = "invalid Content-Range";
      code = BAD_REQUEST;
      goto __return_put;
    }

    uint64_t end, range, fsize;
    char *rangeS = strdup(header->contentRange + strlen("bytes ")), *ctx;
    char *startS = strtok_s(rangeS, "-", &ctx);
    char *endS = strtok_s(NULL, "/", &ctx);
    char *fsizeS = strtok_s(NULL, "/", &ctx);
    if (parseU64(startS, &start) != 0 || parseU64(endS, &end) != 0 ||
        parseU64(fsizeS, &fsize) != 0 || end >= fsize || start > end) {
      if (rangeS) free(rangeS);
      code = BAD_REQUEST;
      status = "invalid Content-Range";
      goto __return_put;
    }
    if (rangeS) free(rangeS);

    if (fsize != (uint64_t) st.st_size) {
      code = OUT_OF_RANGE;
      snprintf(options, sizeof(options)-1, "Content-Range: bytes */%lld\r\n", st.st_size);
      goto __return_put;
    }

    range = (end - start) + 1;
    if (range != contentLength) {
      code = BAD_REQUEST;
      status = "Content-Length does not match range";
      goto __return_put;
    }

    // copy to tmp for editing
    if (!CopyFileA(fullpath, tmp, TRUE)) {
      DWORD err = GetLastError();
      if (err == ERROR_SHARING_VIOLATION || err == ERROR_ACCESS_DENIED) {
        code = FORBIDDEN;
        status = "Forbidden: target locked";
      } else code = SERVER_ERROR;
      goto __return_put;
    }
    goto write2file;
  }

  char* folderpath = strdup(fullpath);
  char* lastSlash = strrchr(folderpath, '\\');
  lastSlash[0] = '\0';
  if (!(folderpath && _stat64(folderpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFDIR)) { // check if for folder exists
    code = CONFLICT;
    status = "Conflict: parent path missing";
  } else if (_stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFDIR) { // check if target exists and is a directory
    code = CONFLICT;
    status = "Conflict: target is a directory";
  }
  if (folderpath) free(folderpath);
  if (code == CONFLICT) goto __return_put;

  // missing content length
  if (!header->contentLength) {
    code = LENGTH_REQUIRED;
    status = "Length Required";
    goto __return_put;
  } else if (parseU64(header->contentLength, &contentLength) != 0 || contentLength > config->maxUploadSize) { // too large content
    code = CONTENT_TOO_LARGE;
    status = "Content Too Large";
    goto __return_put;
  }

  // match precondition
  if (header->ifNoneMatch && strcmp(header->ifNoneMatch, "*") == 0 &&
      _stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFREG) {
    code = PRECONDITION_FAILED;
    status = "Precondition Failed";
    goto __return_put;
  }

  // update if file exists
  if (_stat64(fullpath, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFREG) code = NO_CONTENT;
  else code = CREATED;

write2file:
  // write to disk
  http_resp_code_t rcode = readFile2Disk(info->sock, header, tmp, start, contentLength);
  code = (rcode == CREATED) ? code : rcode;

  // move file
  if (rcode == NO_CONTENT || rcode == CREATED) {
    if (!MoveFileExA(tmp, fullpath, MOVEFILE_REPLACE_EXISTING)) {
      DWORD err = GetLastError();
      if (err == ERROR_SHARING_VIOLATION || err == ERROR_ACCESS_DENIED) {
        code = FORBIDDEN;
        status = "Forbidden: target locked";
      }
      DeleteFileA(tmp);
    }
  } else DeleteFileA(tmp);

  // reply to socket
  if (code == NO_CONTENT || code == CREATED) {
    _stat64(fullpath, &st);
    file_validator_t validator = genValidator(st);
    snprintf(options, sizeof(options),
      "ETag: %s\r\n"
      "Last-Modified: %s\r\n",
      validator.etag, validator.last_mod
    );
    if (code == CREATED)
      snprintf(options+strlen(options), sizeof(options)-1, "Location: %s\r\n", path);
  }

__return_put:
	if (code != CLIENT_ERROR) {
    // write issues
    if (code == SERVER_ERROR) {
      if (errno == ENOSPC) {
        code = INSUFFICIENT_STORAGE;
        status = "Insufficient Storage";
      } else if (errno == EACCES) {
        code = FORBIDDEN;
        status = "Forbidden: target locked";
      } else {
        status = interpretCode(code);
        code = SERVER_ERROR;
      }
    }

    if (!status) status = interpretCode(code);
    httpReply(info, code, MIME_plain, status, strlen(status), options);
	}

	if (fullpath) free(fullpath);
	if (path) free(path);
  return code;
}

void getTempFile(const char *fullpath, const worker_params_t* info, char *out) {
  // tmp file for write
  snprintf(out, MAX_PATH-1, "%s.tmp.%lu.%lu", fullpath,
      (unsigned long) GetCurrentThreadId(), 
      (unsigned long) InterlockedIncrement(info->g_tmp_seq)
  );
}

http_resp_code_t readFile2Disk(SOCKET client, const req_header_t* header, const char* tmpFile, uint64_t start, uint64_t contentLength) {
  http_resp_code_t code = CREATED;

  FILE *target = NULL;
  struct __stat64 st;
  if (_stat64(tmpFile, &st) == 0) {
    // patching a file
    code = NO_CONTENT;
    target = fopen(tmpFile, "r+b");
    _fseeki64(target, (__int64) start, SEEK_SET);
  } else target = fopen(tmpFile, "wb");
  if (!target) return SERVER_ERROR;

  if (header->partialDataLen == 0 || fwrite(header->partialData, 1, header->partialDataLen, target) == (size_t) header->partialDataLen) {
    ssize_t n;
    uint64_t written = header->partialDataLen, chunkSize = SHARE_CHUNK_SIZE; // use 32kb
    char* chunk = (char*) malloc(chunkSize);
    if (!chunk) code = SERVER_ERROR;
    else {
      while (written < contentLength) {
        uint64_t r = ((contentLength - written) > chunkSize) ? chunkSize : contentLength - written;
        if ((n = recv(client, chunk, r, 0)) <= 0) {
          if (n < 0) code = REQUEST_TIMEOUT;
          else code = CLIENT_ERROR;
          break;
        }
        if (fwrite(chunk, 1, n, target) != (size_t) n) {
          code = SERVER_ERROR; break;
        }
        written += n;
      }
      free(chunk);
    }
    if (fflush(target) != 0 && !(code == CLIENT_ERROR || code == REQUEST_TIMEOUT)) code = SERVER_ERROR;
  } else code = SERVER_ERROR;
  fclose(target);
  return code;
}

http_resp_code_t writeFile2Socket(SOCKET client, const char* header, const char* fullpath, uint64_t start, uint64_t end) {
  http_resp_code_t code = OK;
	// serve file
	FILE *file = fopen(fullpath, "rb");
	if (!file) {
		code = SERVER_ERROR;
	} else {
		// 32 kb chunk on heap, thread only get 1mb of stack
		uint64_t sent = 0, range = end - start, chunkSize = SHARE_CHUNK_SIZE;
		char* chunk = (char*) malloc(chunkSize);
		if (!chunk) {
			code = SERVER_ERROR;
		} else {
			send(client, header, strlen(header), 0);
			while (sent < range) {
				// set cursor to the sent bytes offset
				_fseeki64(file, (__int64) start + sent, SEEK_SET);

				uint64_t r = ((range - sent) > chunkSize) ? chunkSize : range - sent;
				fread(chunk, 1, r, file);
				int snt = send(client, chunk, r, 0);
				if (snt < 0) {
					code = CLIENT_ERROR;
					break;
				}
				sent += snt;
			}
			if (chunk) free(chunk);
		}
		fclose(file);
	}
  return code;
}

void allowedMethods(const config_t* config, const char *route, char** methods) {
  size_t len = 64, slen = 0;
  *methods = (char*) malloc(len + 1);
  if (!config || !route || putAllowed(config, route) == 0) {
    snprintf(*methods, len, "PUT, PATCH, DELETE, ");
    slen = strlen(*methods);
  }
  snprintf(*methods+slen, len-slen, "GET, OPTIONS, HEAD");
}

char *resolveRoute(const char* route) {
  if (strcmp(route, "/") == 0) return strdup("/");
	char pwd[MAX_PATH] = {0}, routedir[MAX_PATH] = {0};
	// ensure route starts with '/'
	if (!route || route[0] != '/') return NULL;
	// reject alternative data stream "/index.html::$DATA"
	if (strchr(route, ':') != NULL) return NULL;

	// absolute path
	if (_fullpath(pwd, ".", MAX_PATH) == NULL) return NULL;
	// remove trailing '\\'
	size_t rootLen = strlen(pwd);
	if (rootLen > 3 && pwd[rootLen-1] == '\\') {
		pwd[rootLen-1] = '\0'; rootLen--;
	}

	// resolve ../ and ./
	if (_fullpath(routedir, route+1, MAX_PATH) == NULL) return NULL;
	// check file in safe root path caseinsitive
	if (_strnicmp(pwd, routedir, rootLen) != 0) return NULL;
	// prevent sibling-directory bypass "C:\www" and target is "C:\www-secret"
	if (routedir[rootLen] != '\0' && routedir[rootLen] != '\\') return NULL;

  // minus pwd
  char *relroute = strdup(routedir+rootLen);

  // replace '\\' with '/'
  char *bslash = strchr(relroute, '\\');
  while (bslash) {
    bslash[0] = '/';
    bslash = strchr(relroute, '\\');
  }

	return relroute;
}

int putAllowed(const config_t* config, const char* target) {
  if (!target || target[0] != '/') return 1;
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

  // get base name
  const char *base = strrchr(fname, '/');
  if (!base) base = fname;
  else base++;
  size_t len = strlen(base);

  // 2. Reject trailing spaces or periods (invalid in Windows/NTFS)
  if (base[len - 1] == ' ' || base[len - 1] == '.') return 1;

  // 3. Reject illegal NTFS characters (< > : " / \ | ? *) and ASCII control chars (0-31)
  const char* illegal = "<>:\"/\\|?*";
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)base[i];
    if (c < 32 || strchr(illegal, c) != NULL) return 1;
  }

  // 4. Extract base name before the first dot (e.g., "nul.txt" -> "nul")
  // Windows treats reserved names with extensions as invalid device names too
  size_t base_len = 0;
  while (base_len < len && base[base_len] != '.') base_len++;

  // 5. Reject reserved DOS device names (case-insensitive)
  // CON, PRN, AUX, NUL, COM1-COM9, LPT1-LPT9
  if (base_len == 3) {
    if (_strnicmp(base, "CON", 3) == 0 ||
        _strnicmp(base, "PRN", 3) == 0 ||
        _strnicmp(base, "AUX", 3) == 0 ||
        _strnicmp(base, "NUL", 3) == 0) {
        return 1;
    }
  } else if (base_len == 4) {
    if ((_strnicmp(base, "COM", 3) == 0 || _strnicmp(base, "LPT", 3) == 0) &&
      (base[3] >= '1' && base[3] <= '9')) return 1;
  }
  return 0; // Valid filename
}
