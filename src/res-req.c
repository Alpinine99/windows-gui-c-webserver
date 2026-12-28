#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

#include <locale.h>
#include <time.h>

#include <res-req.h>
#include <http_mime.h>

#include <defs.h>
#include <windows.h>

#ifndef _UCRT
#error "This source requires the windows UCRT runtime (compile with MSYS2 ucrt64 or MSVC)"
#endif


static int hex2int(char c);

char* resolveSafePath(const char* path, const config_t* config) {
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
	if (n < 0 || (size_t) n >= MAX_PATH) return NULL;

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

const char *getMime(const char *path) {
	char *ext = strrchr(path, '.');

	if (ext == NULL ||
			(strrchr(path, '/') && ext < strrchr(path, '/')) ||
			(strrchr(path, '\\') && ext < strrchr(path, '\\')) ||
			ext[1] == '\0') ext = "";
	else ++ext;

	// Ignore a dot at the start of the filename (for example, ".env").
	if (strlen(ext) > 0 && ext == path + strlen(path) - strlen(ext) && ext > path &&
			ext[-1] == '.' && (ext - 1 == path || ext[-2] == '/' || ext[-2] == '\\')) ext = "";

	if (strcmp(ext, "txt") == 0) return MIME_plain;
	else if (strcmp(ext, "html") == 0 || strcmp(ext, "htm") == 0) return MIME_html;
	else if (strcmp(ext, "css") == 0) return MIME_css;
	else if (strcmp(ext, "js") == 0) return MIME_js;
	else if (strcmp(ext, "json") == 0) return MIME_json;
	else if (strcmp(ext, "xml") == 0) return MIME_xml;
	else if (strcmp(ext, "pdf") == 0) return MIME_pdf;
	else if (strcmp(ext, "zip") == 0) return MIME_zip;
	else if (strcmp(ext, "gz") == 0) return MIME_gzip;
	else if (strcmp(ext, "bin") == 0) return MIME_octet;
	else if (strcmp(ext, "form") == 0) return MIME_form;
	else if (strcmp(ext, "multipart") == 0) return MIME_multipart;
	else if (strcmp(ext, "png") == 0) return MIME_png;
	else if (strcmp(ext, "jpg") == 0 || strcmp(ext, "jpeg") == 0) return MIME_jpeg;
	else if (strcmp(ext, "gif") == 0) return MIME_gif;
	else if (strcmp(ext, "svg") == 0) return MIME_svg;
	else if (strcmp(ext, "webp") == 0) return MIME_webp;
	else if (strcmp(ext, "ico") == 0) return MIME_ico;
	else if (strcmp(ext, "mp3") == 0) return MIME_mp3;
	else if (strcmp(ext, "wav") == 0) return MIME_wav;
	else if (strcmp(ext, "mp4") == 0) return MIME_mp4;
	else if (strcmp(ext, "webm") == 0) return MIME_webm;
	else if (strcmp(ext, "csv") == 0) return MIME_csv;
	else if (strcmp(ext, "md") == 0 || strcmp(ext, "markdown") == 0) return MIME_markdown;
	else if (strcmp(ext, "rtf") == 0) return MIME_rtf;
	else if (strcmp(ext, "doc") == 0) return MIME_doc;
	else if (strcmp(ext, "docx") == 0) return MIME_docx;
	else if (strcmp(ext, "xls") == 0) return MIME_xls;
	else if (strcmp(ext, "xlsx") == 0) return MIME_xlsx;
	else return MIME_octet;
}

void initHeader(req_header_t* header) {
  // NULL initialize the header
	header->method           = NULL; header->path         = NULL; header->version       = NULL;
	header->accept           = NULL; header->host         = NULL; header->referer       = NULL;
	header->userAgent        = NULL; header->range        = NULL; header->ifNoneMatch   = NULL;
  header->ifModifiedSince  = NULL; header->origin       = NULL; header->ACRMethod     = NULL;
  header->ACRHeaders       = NULL; header->contentType  = NULL; header->contentRange  = NULL;
  header->contentLength    = NULL; header->options      = NULL; header->partialData   = NULL;
  header->partialDataLen   = 0;

}

void freeHeader(req_header_t *header) {
  // free every header string
  if (header->method) free(header->method);
  if (header->path) free(header->path);
  if (header->version) free(header->version);

  if (header->accept) free(header->accept);
  if (header->host) free(header->host);
  if (header->referer) free(header->referer);
  if (header->userAgent) free(header->userAgent);
  if (header->range) free(header->range);

  if (header->ifNoneMatch) free(header->ifNoneMatch);
  if (header->ifModifiedSince) free(header->ifModifiedSince);

  if (header->origin) free(header->origin);
  if (header->ACRMethod) free(header->ACRMethod);
  if (header->ACRHeaders) free(header->ACRHeaders);

  if (header->contentType) free(header->contentType);
  if (header->contentRange) free(header->contentRange);
  if (header->contentLength) free(header->contentLength);

  if (header->options) free(header->options);

  if (header->partialData) free(header->partialData);
  if (header) free(header);
}

char* decodeUri(const char* uri) {
	if (!uri) return NULL;
	char* decoded = (char*) malloc(strlen(uri) + 1);
	size_t pos = 0;
	for (int i=0; uri[i] != '\0'; i++) {
    // skip query
    if (uri[i] == '?') break;
		if (uri[i] == '%') {
			if (!isxdigit((unsigned char)uri[i+1]) ||
					!isxdigit((unsigned char)uri[i+2])) {
				free(decoded);
				return NULL;
			}
			int h = hex2int(uri[i+1]);
			int l = hex2int(uri[i+2]);
			char decd = (char)((h << 4) | l);
			if (decd == '\0') {
				free(decoded);
				return NULL;
			}
			decoded[pos++] = decd;
			i += 2;
		} else {
			decoded[pos++] = uri[i];
		}
	}
	decoded[pos] = '\0';

  // resolve ../ ./
  char path[MAX_PATH] = {0};
  if (_fullpath(path, decoded, MAX_PATH) == NULL) {
  }

	return decoded;
}

static int hex2int(char c) {
	if (c >= '0' && c <= '9') return c - '0';  			// 0-9
	if (c >= 'a' && c <= 'f') return c - 'a' + 10; 	// 10-15
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;	// 10-15
	return -1;
}

const char* interpretCode(http_resp_code_t code) {
	switch(code) {
    case CLIENT_ERROR:            return "Client Error";

		case OK:                      return "Ok";
		case CREATED:                 return "Created";
		case NO_CONTENT:              return "No Content";
		case PARTIAL:                 return "Partial Content";

		case NOT_MODIFIED:            return "Not Modified";

		case BAD_REQUEST:             return "Bad Request";
		case UNAUTHORISED:            return "Unauthorized";
		case FORBIDDEN:               return "Forbidden";
		case NOT_FOUND:               return "File Not Found";
		case METHOD_NOT_ALLOWED:      return "Method Not Allowed";
		case REQUEST_TIMEOUT:         return "Request Timeout";
		case CONFLICT:                return "Conflict";
		case PRECONDITION_FAILED:     return "Precondition Failed";
		case LENGTH_REQUIRED:         return "Length Required";
		case CONTENT_TOO_LARGE:       return "Content Too Large";
		case UNSUPPORTED_MEDIA:       return "Unsupported Media Type";
		case OUT_OF_RANGE:            return "Range Not Satisfiable";
    case INSUFFICIENT_STORAGE:    return "Insufficient Storage";
    case HEADER_TOO_LONG:         return "Request Header Fields Too Large";

		case NOT_IMPLEMENTED:         return "Not Implemented";
		case SERVER_ERROR: 
		default:                      return "Internal server error";
	};
}

char* formatHeader(const req_header_t* header) {
	char* buf = (char*) malloc(1024 + 512);
	snprintf(buf, 1024 + 511, 
		"---------- header ----------\r\n"
		"[METHOD] %s\r\n" "[PATH] %s\r\n" "[VERSION] %s\r\n" "[HOST] %s\r\n"
    "[ACCEPT] %s\r\n" "[REFERRER] %s\r\n" "[RANGE] %s\r\n"
    "[IF-NONE-MATCH] %s\r\n" "[IF-MODIFIED-SINCE] %s\r\n"
		"[ORIGIN] %s\r\n" "[ACCESS-CONTROL-REQUEST-METHOD] %s\r\n"
    "[ACCESS-CONTROL-REQUEST-HEADERS] %s\r\n" "[CONTENT-LENGTH] %s\r\n"
    "[CONTENT-RANGE] %s\r\n" "[CONTENT-TYPE] %s\r\n" "[USER-AGENT] %s\r\n"
		"[OPTIONS] %s\r\n" "[PARTIAL-DATA] %s\r\n"
		"----------------------------\r\n",
		header->method, header->path, header->version, header->host, header->accept,
		header->referer, header->range, header->ifNoneMatch, header->ifModifiedSince,
    header->origin, header->ACRMethod, header->ACRHeaders, header->contentLength,
    header->contentRange, header->contentType, header->userAgent, header->options,
    header->partialData
	);
	return buf;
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

http_resp_code_t readHeader(const worker_params_t* info, req_header_t** reqheader) {
  SOCKET sock = info->sock;
  http_resp_code_t code = OK;
  char *reqBuf = NULL;
  *reqheader = (req_header_t*) malloc(sizeof(req_header_t));
  req_header_t *header = *reqheader;
	if (!header) {
    code = SERVER_ERROR;
    goto __reply_error;
  }

  reqBuf = (char*) malloc(MAX_HEADER_LEN + 1);
  if (!reqBuf) {
    code = SERVER_ERROR;
    goto __reply_error;
  }

  initHeader(header);
  // read from socket
  ssize_t n, foundEnd = 0;
  uint64_t read = 0;

  while (read < MAX_HEADER_LEN) {
    uint64_t r = ((MAX_HEADER_LEN - read) > 512) ? 512 : (MAX_HEADER_LEN - read);
    if ((n = recv(sock, reqBuf + read, (int) r, 0)) < 0) {
      // recv timeout
      code = REQUEST_TIMEOUT;
      goto __reply_error;
    } else if (n == 0) {
      // client disconnected cleanly
      code = CLIENT_ERROR;
      goto __reply_error;
    } else {
      read += (uint64_t) n;
      reqBuf[read] = '\0';

      // complete headers
      if (strstr(reqBuf, "\r\n\r\n")) {
        foundEnd = 1; break;
      }
    }
  }

  if (!foundEnd) {
    code = HEADER_TOO_LONG;
__reply_error:
    if (code != CLIENT_ERROR) {
      // log error to socket
      const char *status = interpretCode(code);
      httpReply(info, code, MIME_plain, status, strlen(status), NULL);
    }

    if (reqBuf) free(reqBuf);
    if (*reqheader) freeHeader(*reqheader);
    return code;
  }

  char *data = strstr(reqBuf, "\r\n\r\n");
  data[0] = '\0';
  uint64_t dlen = read - strlen(reqBuf) - strlen("\r\n\r\n");
  header->partialData = (char*) malloc(dlen);
  if (header->partialData) {
    memcpy(header->partialData, data + strlen("\r\n\r\n"), dlen);
    header->partialDataLen = dlen;
  } else {
    code = SERVER_ERROR;
    goto __reply_error;
  }

  if (!reqBuf || strlen(reqBuf) == 0) {
    code = BAD_REQUEST;
    goto __reply_error;
  }
	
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
		} else if (strncasecmp(tok, key_range, strlen(key_range)) == 0) {
			tok += strlen(key_range);
			cln = cleanSpace(tok);
			header->range = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_if_none_match, strlen(key_if_none_match)) == 0) {
			tok += strlen(key_if_none_match);
			cln = cleanSpace(tok);
			header->ifNoneMatch = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_if_modified_since, strlen(key_if_modified_since)) == 0) {
			tok += strlen(key_if_modified_since);
			cln = cleanSpace(tok);
			header->ifModifiedSince = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_origin, strlen(key_origin)) == 0) {
			tok += strlen(key_origin);
			cln = cleanSpace(tok);
			header->origin = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_access_control_request_method, strlen(key_access_control_request_method)) == 0) {
			tok += strlen(key_access_control_request_method);
			cln = cleanSpace(tok);
			header->ACRMethod = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_access_control_request_headers, strlen(key_access_control_request_headers)) == 0) {
			tok += strlen(key_access_control_request_headers);
			cln = cleanSpace(tok);
			header->ACRHeaders = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_content_length, strlen(key_content_length)) == 0) {
			tok += strlen(key_content_length);
			cln = cleanSpace(tok);
			header->contentLength = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_content_range, strlen(key_content_range)) == 0) {
			tok += strlen(key_content_range);
			cln = cleanSpace(tok);
			header->contentRange = cln ? strdup(cln) : NULL;
		} else if (strncasecmp(tok, key_content_type, strlen(key_content_type)) == 0) {
			tok += strlen(key_content_type);
			cln = cleanSpace(tok);
			header->contentType = cln ? strdup(cln) : NULL;
		} else {
			// passing the rest to options
      size_t tok_len = strlen(tok);
      size_t size = tok_len + 3; // \r\n + \0
      size_t offset = header->options ? strlen(header->options) : 0;

      char *opts = (char*) realloc(header->options, offset + size);
      if (opts) {
        header->options = opts;
        snprintf(header->options + offset, size, "%s\r\n", tok);
      }
		}
		tok = strtok_s(NULL, del, &ctx);
	}

  char **opts[] = { &header->method, &header->path, &header->version };
  tok = strtok_s(method_path_version, " ", &ctx);
  for (int i=0; i<3 && tok; i++) {
    *opts[i] = strdup(tok);
    tok = strtok_s(NULL, " ", &ctx);
  }

  if (!header->method || !header->path ||	!header->version) {
    free(method_path_version);
    code = BAD_REQUEST;
    goto __reply_error;
  }
	free(method_path_version);
  free(reqBuf);

	return code;
}

int httpReply(const worker_params_t *info, http_resp_code_t code, const char* mime, const char* status, size_t dlen, const char options[]) {
  char *resp = resp_header(code, mime, status, dlen, info->config, options);
  if (!resp) return 1;
  size_t len = strlen(resp);
  // send to socket
  int err = 0;
  size_t sent = 0, chunkSize = 512;
  while (sent < len) {
    size_t n = ((len-sent) > chunkSize) ? chunkSize : (len-sent);
    int rc = send(info->sock, resp + sent, (int) n, 0);
    if (rc <= 0) {
      err = 1; break;
    }
    sent += (size_t) rc;
  }

  if (resp) free(resp);
  return err;
}

char *resp_header(http_resp_code_t code, const char *mime, const char *status, size_t dlen, const config_t *config, const char options[]) {
	static _locale_t c_loc = NULL;
	if (!c_loc) c_loc = _create_locale(LC_TIME, "C");

	struct tm gmt;
	char date[32] = {0};
	time_t now = time(NULL);
	// _strftime_l requires mingw-w64-ucrt-x86_64-gcc to link
	if (_gmtime64_s(&gmt, &now) != 0 ||
		_strftime_l(date, sizeof(date), "%a, %d %b %Y %H:%M:%S GMT", &gmt, c_loc) == 0) {
		date[0] = '\0';
	}
	
  ssize_t len = 0;
  char *resp = NULL;
	const char* codestr = interpretCode(code);

	if (code == NOT_MODIFIED || code == NO_CONTENT) {
    const char *fmt = 
			"HTTP/1.1 %d %s\r\n"  "Date: %s\r\n"
      "%s"  "Cache-Control: no-cache\r\n\r\n";

    // return character lenth including '\0'
		len = snprintf(NULL, 0, fmt, code, codestr, date, options);
    if (len < 0) return NULL;

    // malloc exact len
    if (!(resp = (char*) malloc(len + 1))) return NULL;
		snprintf(resp, len + 1, fmt, code, codestr, date, options);
	} else {
    const char *fmt =
			"HTTP/1.1 %d %s\r\n"  "Date: %s\r\n"  "Content-Type: %s; charset=utf-8\r\n" "Content-Length: %lld\r\n"
      "Server: %s\r\n"  "%s"  "Connection: close\r\n" "Cache-Control: no-cache\r\n\r\n"  "%s";

    // gen error page if specified
    char *data = NULL;
    if (status && strlen(status) > 0) {
      if (config->errorPageTemp) {
        switch (code) {
          case BAD_REQUEST:         case UNAUTHORISED:      case FORBIDDEN:         case NOT_FOUND:
          case METHOD_NOT_ALLOWED:  case REQUEST_TIMEOUT:   case CONFLICT:          case LENGTH_REQUIRED:
          case PRECONDITION_FAILED: case CONTENT_TOO_LARGE: case UNSUPPORTED_MEDIA: case OUT_OF_RANGE:
          case HEADER_TOO_LONG:     case SERVER_ERROR:      case NOT_IMPLEMENTED:   case INSUFFICIENT_STORAGE:
            ssize_t n = genErrorPage(config, code, status, &data);
            if (n > 0) {
              mime = MIME_html;
              dlen = (size_t) n;
              break;
            }
          default:
            data = strdup(status);
        };
      } else data = strdup(status);
    }

    // get exact len
		len = snprintf(
      NULL, 0, fmt, code, codestr, date, mime, dlen, config->serverName, options ? options : "", data ? data : ""
    );
    if (len < 0) return NULL;

    if (!(resp = (char*) malloc(len + 1))) return NULL;
		snprintf(
      resp, len + 1, fmt, code, codestr, date, mime, dlen, config->serverName, options ? options : "", data ? data : ""
    );
    if (data) free(data);
	}

	return resp;
}

ssize_t genErrorPage(const config_t *config, http_resp_code_t code, const char *error, char** page) {
  *page = NULL;
  FILE *template = NULL;
  struct __stat64 st;
  if (_stat64(config->errorPageTemp, &st) != 0 || !(st.st_mode & _S_IFREG)) goto no_page;

  template = fopen(config->errorPageTemp, "rb");
  if (!template) goto no_page;

  size_t cap = (size_t)st.st_size + 64 + strlen(error) * 2;
  *page = (char *)malloc(cap);
  if (!*page) goto no_page;

  size_t read = 0;
  char _line[1024];
  const size_t code_ph_len = strlen(HTTP_CODE_PLACEHOLDER);
  const size_t err_ph_len  = strlen(HTTP_ERROR_PLACEHOLDER);

  while (fgets(_line, sizeof(_line), template) != NULL) {
    const char *line = _line;
    while (*line != '\0') {
      const char *codeph = strstr(line, HTTP_CODE_PLACEHOLDER);
      const char *errph  = strstr(line, HTTP_ERROR_PLACEHOLDER);

      // Pick whichever placeholder appears first on this line
      const char *next = NULL;
      int is_code = 0;
      if (codeph && (!errph || codeph < errph)) {
        next = codeph;
        is_code = 1;
      } else if (errph) {
        next = errph;
      }

      size_t chunk_len = next ? (size_t)(next - line) : strlen(line);
      char code_buf[16];
      const char *rep = "";
      size_t rep_len = 0;

      if (next) {
        if (is_code) {
          snprintf(code_buf, sizeof(code_buf), "%d", code);
          rep = code_buf;
          rep_len = strlen(code_buf);
        } else {
          rep = error;
          rep_len = strlen(error);
        }
      }

      // Grow output buffer if needed (+1 for '\0')
      if (read + chunk_len + rep_len + 1 > cap) {
        cap = (read + chunk_len + rep_len + 1) * 2;
        char *tmp = (char *)realloc(*page, cap);
        if (!tmp) goto no_page;
        *page = tmp;
      }

      memcpy(*page + read, line, chunk_len);
      read += chunk_len;

      if (next) {
        memcpy(*page + read, rep, rep_len);
        read += rep_len;
        line = next + (is_code ? code_ph_len : err_ph_len);
      } else {
        break;
      }
    }
  }

  (*page)[read] = '\0';
  fclose(template);
  return read;

no_page:
  if (*page) free(*page);
  if (template) fclose(template);
  return -1;
}
