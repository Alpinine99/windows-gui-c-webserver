#pragma once

#include <stdint.h>

#include <http_mime.h>
#include <worker.h>
#include <cache-config.h>

#include <windows.h>
#include <local-types/dtypes.h>

#define key_host                             "host:"
#define key_accept                           "accept:"
#define key_referer                          "referer:"
#define key_range                            "range:"
#define key_user_agent                       "user-agent:"
#define key_if_none_match                    "If-None-Match:"
#define key_if_modified_since                "If-Modified-Since:"
#define key_origin                           "Origin:"
#define key_access_control_request_method    "Access-Control-Request-Method:"
#define key_access_control_request_headers   "Access-Control-Request-Headers:"
#define key_content_type                     "Content-Type:"
#define key_content_range                    "Content-Range:"
#define key_content_length                   "Content-Length:"


char* cleanSpace(char* s);
void freeHeader(req_header_t* header);
void initHeader(req_header_t* header);
char* formatHeader(const req_header_t* header);

char* decodeUri(const char* uri);
char* resolveSafePath(const char* path, const config_t* config);

const char* getMime(const char* path);
const char* interpretCode(http_resp_code_t code);

http_resp_code_t readHeader(const worker_params_t* info, req_header_t** reqheader);
ssize_t genErrorPage(const config_t *config, http_resp_code_t code, const char *error, char** page);
char *resp_header(http_resp_code_t code, const char *mime, const char *status, size_t dlen, const config_t *config, const char options[]);
int httpReply(const worker_params_t *info, http_resp_code_t code, const char* mime, const char* status, size_t dlen, const char options[]);
