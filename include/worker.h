#pragma once

#include <app.h>


typedef char IPV4_ADDR[INET_ADDRSTRLEN];

typedef struct {
	int id;
	SOCKET sock;
	IPV4_ADDR ip;
	config_t *config;
} worker_params_t;

unsigned __stdcall worker(void* a);

