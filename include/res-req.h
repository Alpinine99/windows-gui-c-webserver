#pragma once

#include <worker.h>
#include <http_mime.h>

#define key_host				"host:"
#define key_accept			"accept:"
#define key_referer			"referer:"
#define key_range				"range:"
#define key_user_agent	"user-agent:"


typedef enum {
	OK 										= 200,
	PARTIAL								= 206,
	BAD_REQUEST 					= 400,
	FORBIDDEN 						= 401,
	NOT_FOUND 						= 404,
	OUT_OF_RANGE					= 416,
	SERVER_ERROR 					= 500,
	NOT_IMPLEMENTED 			= 501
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

	char* options;
} req_header_t;


char* decodeUri(char* uri);
char* resolveSafePath(char* path, config_t* config);

char* interpretCode(http_resp_code_t code);
char* getMime(char* path);

char* resp_header(http_resp_code_t code, const char* mime, char* data, long dlen, config_t* config, char* options);
req_header_t* parseHeader(char* reqBuf);

