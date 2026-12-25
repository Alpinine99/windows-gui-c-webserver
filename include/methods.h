#pragma once

#include <sys/stat.h>
#include <cache-config.h>


typedef struct {
	char etag[64];
	char last_mod[40];
} file_validator_t;


const char* allMethods();
char *resolveRoute(const char* route);
int gmt2time64(const char *str, __time64_t *tout);
file_validator_t genValidator(struct __stat64 st);
void allowedMethods(const config_t* config, const char *route, char** methods);
http_resp_code_t httpPut(const worker_params_t* info, const req_header_t* header, const config_t* config);
http_resp_code_t httpHeadGet(const worker_params_t* info, const req_header_t* header, const config_t* config);
http_resp_code_t httpOptions(const worker_params_t* info, const req_header_t* header, const config_t* config);
http_resp_code_t httpDelete(const worker_params_t* info, const req_header_t* header, const config_t* config);
