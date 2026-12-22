#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <locale.h>
#include <time.h>

#include <windows.h>

#include <res-req.h>
#include <http_mime.h>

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

char *getMime(const char *path) {
	char *ext = strrchr(path, '.');

	if (ext == NULL ||
			(strrchr(path, '/') && ext < strrchr(path, '/')) ||
			(strrchr(path, '\\') && ext < strrchr(path, '\\')) ||
			ext[1] == '\0') ext = "";
	else ++ext;

	// Ignore a dot at the start of the filename (for example, ".env").
	if (strlen(ext) > 0 && ext == path + strlen(path) - strlen(ext) && ext > path &&
			ext[-1] == '.' && (ext - 1 == path || ext[-2] == '/' || ext[-2] == '\\')) ext = "";

	char *mime = NULL;

	if (strcmp(ext, "txt") == 0) mime = strdup(MIME_plain);
	else if (strcmp(ext, "html") == 0 || strcmp(ext, "htm") == 0) mime = strdup(MIME_html);
	else if (strcmp(ext, "css") == 0) mime = strdup(MIME_css);
	else if (strcmp(ext, "js") == 0) mime = strdup(MIME_js);
	else if (strcmp(ext, "json") == 0) mime = strdup(MIME_json);
	else if (strcmp(ext, "xml") == 0) mime = strdup(MIME_xml);
	else if (strcmp(ext, "pdf") == 0) mime = strdup(MIME_pdf);
	else if (strcmp(ext, "zip") == 0) mime = strdup(MIME_zip);
	else if (strcmp(ext, "gz") == 0) mime = strdup(MIME_gzip);
	else if (strcmp(ext, "bin") == 0) mime = strdup(MIME_octet);
	else if (strcmp(ext, "form") == 0) mime = strdup(MIME_form);
	else if (strcmp(ext, "multipart") == 0) mime = strdup(MIME_multipart);
	else if (strcmp(ext, "png") == 0) mime = strdup(MIME_png);
	else if (strcmp(ext, "jpg") == 0 || strcmp(ext, "jpeg") == 0) mime = strdup(MIME_jpeg);
	else if (strcmp(ext, "gif") == 0) mime = strdup(MIME_gif);
	else if (strcmp(ext, "svg") == 0) mime = strdup(MIME_svg);
	else if (strcmp(ext, "webp") == 0) mime = strdup(MIME_webp);
	else if (strcmp(ext, "ico") == 0) mime = strdup(MIME_ico);
	else if (strcmp(ext, "mp3") == 0) mime = strdup(MIME_mp3);
	else if (strcmp(ext, "wav") == 0) mime = strdup(MIME_wav);
	else if (strcmp(ext, "mp4") == 0) mime = strdup(MIME_mp4);
	else if (strcmp(ext, "webm") == 0) mime = strdup(MIME_webm);
	else if (strcmp(ext, "csv") == 0) mime = strdup(MIME_csv);
	else if (strcmp(ext, "md") == 0 || strcmp(ext, "markdown") == 0) mime = strdup(MIME_markdown);
	else if (strcmp(ext, "rtf") == 0) mime = strdup(MIME_rtf);
	else if (strcmp(ext, "doc") == 0) mime = strdup(MIME_doc);
	else if (strcmp(ext, "docx") == 0) mime = strdup(MIME_docx);
	else if (strcmp(ext, "xls") == 0) mime = strdup(MIME_xls);
	else if (strcmp(ext, "xlsx") == 0) mime = strdup(MIME_xlsx);
	else mime = strdup(MIME_octet);
	return mime;
}

char* decodeUri(const char* uri) {
	if (!uri) return NULL;
	char* decoded = (char*) malloc(strlen(uri));
	size_t pos = 0;
	for (int i=0; uri[i] != '\0'; i++) {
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
	return decoded;
}

static int hex2int(char c) {
	if (c >= '0' && c <= '9') return c - '0';  			// 0-9
	if (c >= 'a' && c <= 'f') return c - 'a' + 10; 	// 10-15
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;	// 10-15
	return -1;
}

char* interpretCode(http_resp_code_t code) {
	char* e;
	switch(code) {
		case OK: 								e = "Ok"; break;
		case CREATED: 					e = "Created"; break;
		case NO_CONTENT:				e = "No Content"; break;
		case PARTIAL: 					e = "Partial Content"; break;

		case NOT_MODIFIED:			e = "Not Modified"; break;

		case BAD_REQUEST: 			e = "Bad Request"; break;
		case FORBIDDEN: 				e = "Unauthorized"; break;
		case NOT_FOUND: 				e = "File Not Found"; break;
		case METHOD_NOT_ALLOWED:e = "Method Not Allowed"; break;
		case CONFLICT:          e = "Conflict"; break;
		case OUT_OF_RANGE:			e = "Range Not Satisfiable"; break;

		case NOT_IMPLEMENTED: 	e = "Not Implemented"; break;
		case SERVER_ERROR: 
		default: e = "Internal server error";
	};
	return strdup(e);
}

char* formatHeader(const req_header_t* header) {
	char* buf = (char*) malloc(1024 + 512);
	snprintf(buf, 1024 + 511, 
		"---------- header ----------\r\n"
		"[METHOD] %s\r\n"
		"[PATH] %s\r\n"
		"[VERSION] %s\r\n"
		"[HOST] %s\r\n"
		"[ACCEPT] %s\r\n"
		"[REFERRER] %s\r\n"
		"[RANGE] %s\r\n"
		"[IF-NONE-MATCH] %s\r\n"
		"[IF-MODIFIED-SINCE] %s\r\n"
		"[ORIGIN] %s\r\n"
		"[ACCESS-CONTROL-REQUEST-METHOD] %s\r\n"
		"[ACCESS-CONTROL-REQUEST-HEADERS] %s\r\n"
		"[CONTENT-LENGTH] %s\r\n"
		"[USER-AGENT] %s\r\n"
		"[OPTIONS] %s\r\n"
		"----------------------------\r\n",
		header->method, header->path, header->version, header->host, header->accept,
		header->referer, header->range, header->ifNoneMatch, header->ifModifiedSince,
    header->origin, header->ACRMethod, header->ACRHeaders, header->contentLength,
    header->userAgent, header->options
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

req_header_t* parseHeader(const char* _reqBuf) {
  char *reqBuf = _reqBuf ? strdup(_reqBuf) : NULL;
	if (!reqBuf) return NULL;
	req_header_t* header = (req_header_t*) malloc(sizeof(req_header_t));
	header->method					= NULL;
	header->path						= NULL;
	header->version					= NULL;

	header->accept					= NULL;
	header->host						= NULL;
	header->referer					= NULL;
	header->userAgent				= NULL;
	header->range						= NULL;

	header->ifNoneMatch			= NULL;
	header->ifModifiedSince	= NULL;

	header->origin					= NULL;
	header->ACRMethod				= NULL;
	header->ACRHeaders			= NULL;
	header->contentLength		= NULL;

	header->options					= NULL;
	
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
  free(reqBuf);

	return header;
}

char* resp_header(http_resp_code_t code, const char* mime, const char* data, size_t dlen, const config_t* config, const char options[]) {
	static _locale_t c_loc = NULL;
	if (!c_loc) c_loc = _create_locale(LC_TIME, "C");

	char* resp = (char*) malloc(1024 + dlen);
	char* codestr = interpretCode(code);
	if (!resp || !codestr) return NULL;

	struct tm gmt;
	char date[32] = {0};
	time_t now = time(NULL);
	// _strftime_l requires mingw-w64-ucrt-x86_64-gcc to link
	if (_gmtime64_s(&gmt, &now) != 0 ||
		_strftime_l(date, sizeof(date), "%a, %d %b %Y %H:%M:%S GMT", &gmt, c_loc) == 0) {
		date[0] = '\0';
	}
	
	if (code == NOT_MODIFIED || code == NO_CONTENT) {
		snprintf(resp, 1024, 
			"HTTP/1.1 %d %s\r\n"
			"Date: %s\r\n"
			"%s"
			"Cache-Control: no-cache\r\n\r\n",
			code, codestr, date, options
		);
	} else {
		snprintf(resp, 1024 + dlen - 1, 
			"HTTP/1.1 %d %s\r\n"
			"Date: %s\r\n"
			"Content-Type: %s; charset=utf-8\r\n"
			"Content-Length: %lld\r\n"
			"Server: %s\r\n"
			"%s"
			"Cache-Control: no-cache\r\n\r\n"
			"%s",
			code, codestr, date, mime, dlen,
			config->serverName, options, data ? data : ""
		);
	}
	return resp;
}
