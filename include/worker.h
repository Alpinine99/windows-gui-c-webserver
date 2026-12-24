#pragma once

#include <ws2tcpip.h>

#include <res-req.h>
#include <cache-config.h>

typedef char IPV4_ADDR[INET_ADDRSTRLEN];

typedef struct {
	int id;
	SOCKET sock;
	IPV4_ADDR ip;
	volatile LONG *threadCount;
	volatile LONG *g_tmp_seq;
	const config_t *config;
} worker_params_t;


unsigned __stdcall worker(void* a);
char* logRequest(const worker_params_t* info, const char buf[]);
