#pragma once

#include <app.h>
#include <request.h>
#include <response.h>


typedef char IPV4_ADDR[INET_ADDRSTRLEN];

typedef struct {
	int id;
	SOCKET sock;
	IPV4_ADDR ip;
	config_t *config;
} worker_params_t;

unsigned __stdcall worker(void* a);
req_header_t* parseHeader(char* reqBuf);
char* cleanSpace(char* s);
char* formatHeader(req_header_t* header);
char* logRequest(worker_params_t* info, char* buf);

