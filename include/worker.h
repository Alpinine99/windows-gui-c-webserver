#pragma once

#include <ws2tcpip.h>
#include <local-types/dtypes.h>


unsigned __stdcall worker(void* a);
char* logRequest(const worker_params_t* info, const char buf[]);
