#pragma once

#include <sys/stat.h>
#include <local-types/dtypes.h>


char *resolveRoute(const char* route);
int gmt2time64(const char *str, __time64_t *tout);
file_validator_t genValidator(struct __stat64 st);
void allowedMethods(const config_t* config, const char *route, char** methods);
http_resp_code_t httpPatPut(const worker_params_t* info, const req_header_t* header, const config_t* config);
http_resp_code_t httpDelete(const worker_params_t* info, const req_header_t* header, const config_t* config);
http_resp_code_t httpHeadOptGet(const worker_params_t* info, const req_header_t* header, const config_t* config);
