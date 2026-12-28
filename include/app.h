#pragma once


#include <windows.h>

// app.c
int startApp(HWND hwnd);
int stopApp(void);
int getUrl(char *out, size_t size);
