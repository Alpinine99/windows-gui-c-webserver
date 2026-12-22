#pragma once


char* timestamp(void);
char* helpPage(void);

char* runtimeError(const char ctx[]);
char* logInfo(const char ctx[]);
char* logWarning(const char ctx[]);
char* error(const char ctx[]);
char* configSuccessful(const char ctx[]);
