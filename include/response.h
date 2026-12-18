#pragma once

#include <worker.h>
#include <http_mime.h>

typedef enum {
	OK = 200, NOT_FOUND = 404, SERVER_ERROR = 501, FORBIDDEN = 401
} http_resp_code_t;

/*
HTTP/1.1 200 OK
Date: Fri, 18 Dec 2026 12:36:00 GMT
Content-Type: application/json; charset=utf-8
Content-Length: 43
Cache-Control: no-cache

{"status": "success", "user_id": 1024}
*/

char* resp_header(http_resp_code_t code, const char* mime, char* data, long dlen);

