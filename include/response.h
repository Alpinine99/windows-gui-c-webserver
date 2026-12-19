#pragma once

#include <worker.h>
#include <http_mime.h>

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


char* resp_header(http_resp_code_t code, const char* mime, char* data, long dlen, config_t* config, char* options);
char* interpretCode(http_resp_code_t code);
char* decodeUri(char* uri);

