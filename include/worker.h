#pragma once

#include <res-req.h>
#include <cache-config.h>

typedef char IPV4_ADDR[INET_ADDRSTRLEN];

typedef struct {
	int id;
	SOCKET sock;
	IPV4_ADDR ip;
	volatile LONG *threadCount;
	config_t *config;
} worker_params_t;

typedef struct {
	char etag[64];
	char last_mod[40];
} file_validator_t;

unsigned __stdcall worker(void* a);
req_header_t* parseHeader(char* reqBuf);
char* logRequest(worker_params_t* info, char buf[]);
