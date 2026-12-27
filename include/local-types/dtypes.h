#pragma once

#include <stdint.h>
#include <ws2tcpip.h>
#include <defs.h>
#include <windows.h>


// cache-config
typedef struct {
  uint32_t MAGIC;
  uint32_t VERSION;
  WINDOWPLACEMENT wp;
} AppCache;

typedef struct {
	HWND hwnd;
  DWORD timeout_s;
	LONG maxThreads;
	unsigned short port;
	uint64_t maxUploadSize;

	const char*	path;
	const char*	address;
	const char*	serverName;
	const char* uploadRoutes;
  const char* errorPageTemp;
} config_t;


// res-req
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


// methods
typedef struct {
	char etag[64];
	char last_mod[40];
} file_validator_t;


// worker
typedef char IPV4_ADDR[INET_ADDRSTRLEN];

typedef struct {
	int id;
	SOCKET sock;
	IPV4_ADDR ip;
	volatile LONG *threadCount;
	volatile LONG *g_tmp_seq;
	const config_t *config;
} worker_params_t;
