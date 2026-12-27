#pragma once

#include <windows.h>

#define BUTTON_HEIGHT     30
#define BUTTON_WIDTH      100
#define BUTTON_MARGIN     5

#define IDC_BUTTON_BASE   109


void configureControls(HWND hwnd, HINSTANCE hInst, int width, int height);
void controlCallback(HWND hwnd, int trigger);
void resizeControls(HWND hwnd, int width, int height);
