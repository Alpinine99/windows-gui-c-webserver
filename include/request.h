#pragma once


#define key_host				"host:"
#define key_accept			"accept:"
#define key_referer			"referer:"
#define key_range				"range:"
#define key_user_agent	"user-agent:"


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

req_header_t* parseHeader(char* reqBuf);

