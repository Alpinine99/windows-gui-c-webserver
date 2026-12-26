#pragma once

#include <stdint.h>
#include <cache-config.h>

#include <windows.h>
#include <http_mime.h>

#define key_host                             "host:"
#define key_accept                           "accept:"
#define key_referer                          "referer:"
#define key_range                            "range:"
#define key_user_agent                       "user-agent:"
#define key_if_none_match                    "If-None-Match:"
#define key_if_modified_since                "If-Modified-Since:"
#define key_origin                           "Origin:"
#define key_access_control_request_method    "Access-Control-Request-Method:"
#define key_access_control_request_headers   "Access-Control-Request-Headers:"
#define key_content_type                     "Content-Type:"
#define key_content_range                    "Content-Range:"
#define key_content_length                   "Content-Length:"


typedef enum {
	CLIENT_ERROR					= -1,

	OK 										= 200,
	CREATED 							= 201,
	NO_CONTENT						= 204,
	PARTIAL								= 206,

	NOT_MODIFIED					= 304,

	BAD_REQUEST 					= 400,
	UNAUTHORISED					= 401,
	FORBIDDEN 						= 403,
	NOT_FOUND 						= 404,
	METHOD_NOT_ALLOWED 		= 405,
  REQUEST_TIMEOUT       = 408,
	CONFLICT           		= 409,
	LENGTH_REQUIRED    		= 411,
	PRECONDITION_FAILED		= 412,
	CONTENT_TOO_LARGE 		= 413,
	UNSUPPORTED_MEDIA 		= 415,
	OUT_OF_RANGE					= 416,
  HEADER_TOO_LONG       = 431,

	SERVER_ERROR 					= 500,
	NOT_IMPLEMENTED 			= 501,
	INSUFFICIENT_STORAGE	= 507
} http_resp_code_t;

typedef struct {
	char* method;
	char* path;
	char* version;

	char* accept;
	char* host;
	char* referer;
	char* userAgent;
	char* range;

	char* ifNoneMatch;
	char* ifModifiedSince;

	char* origin;
	char* ACRMethod;
	char* ACRHeaders;

  char* contentType;
  char* contentRange;
  char* contentLength;

	char* options;

  char* partialData;
  uint64_t partialDataLen;
} req_header_t;


char* cleanSpace(char* s);
char* formatHeader(const req_header_t* header);

char* decodeUri(const char* uri);
char* resolveSafePath(const char* path, const config_t* config);

const char* interpretCode(http_resp_code_t code);
const char* getMime(const char* path);

char* resp_header(http_resp_code_t code, const char* mime, const char* data, size_t dlen, const config_t* config, const char options[]);
http_resp_code_t readHeader(SOCKET sock, const config_t* config, req_header_t** reqheader);
