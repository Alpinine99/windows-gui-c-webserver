#pragma once


#define key_host				"host:"
#define key_accept			"accept:"
#define key_referer			"referer:"
#define key_user_agent	"user-agent:"

/*
 * GET / HTTP/1.1
 * Host: localhost:6200
 * Connection: keep-alive
 * User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Safari/537.36
 * Accept: text/html,application/xhtml+xml,application/xml;q=0.9,image/jxl,image/avif,image/webp,image/apng,* / *;q=0.8,application/signed-exchange;v=b3;q=0.7
*/

typedef struct {
	char* method;
	char* path;
	char* version;

	char* accept;

	char* host;
	char* referer;
	char* userAgent;

	char* options;
} req_header_t;

