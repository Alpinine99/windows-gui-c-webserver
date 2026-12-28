#include <stdio.h>
#include <stdlib.h>

#include <cache-config.h>
#include <app.h>
#include <defs.h>
#include <formatter.h>
#include <controls.h>

#include <windows.h>
#include <dwmapi.h>

#define IDI_APP_ICON  101
#define IDC_CONSOLE_OUTPUT 101

static HWND hConsoleEdit		= NULL;
static HFONT hMonoFont			= NULL;
static HBRUSH hDarkBrush		= NULL;

void exitError(const char* context);
void printConsole(HWND hEdit, char* text);
LRESULT CALLBACK win_callback(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);


int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInst, LPSTR args, int ncmdshow) {
  (void) hPrevInst;
  (void) args;
  WNDCLASSEXA wc = {0};
  wc.cbSize = sizeof(WNDCLASSEXA);
  wc.lpfnWndProc = win_callback;
  wc.hInstance = hInst;
  wc.lpszClassName = "winwebs-window-class";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(MAIN_WIN_BG_COLOR);

  // load icon
  wc.hIcon = (HICON) LoadImageA(
    hInst, MAKEINTRESOURCEA(IDI_APP_ICON), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR
  );
  wc.hIconSm = (HICON) LoadImageA(
    hInst, MAKEINTRESOURCEA(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR
  );

  if (!RegisterClassExA(&wc)) exitError("Could not register window class");

  // CreateWindowExA(DWORD dwExStyle,LPCSTR lpClassName,LPCSTR lpWindowName,DWORD dwStyle,int X,int Y,int nWidth,int nHeight,HWND hWndParent,HMENU hMenu,HINSTANCE hInstance,LPVOID lpParam)
  HWND hwnd = CreateWindowExA(
    0, "winwebs-window-class", NAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
    CW_USEDEFAULT, CW_USEDEFAULT, WIN_WIDTH, WIN_HEIGHT, NULL, NULL, hInst, NULL
  );

  // load initial settings
  AppCache cache;
  if (loadCache(&cache) == 0) {
    cache.wp.length = sizeof(WINDOWPLACEMENT);
    int w = cache.wp.rcNormalPosition.right - cache.wp.rcNormalPosition.left;
    int h = cache.wp.rcNormalPosition.bottom - cache.wp.rcNormalPosition.top;
    if (w >= 300 && h >= 200) SetWindowPlacement(hwnd, &cache.wp);
    else ShowWindow(hwnd, SW_SHOWNORMAL);
  } else ShowWindow(hwnd, ncmdshow);
  UpdateWindow(hwnd);

	// start the app with passed arguments
	PostMessageA(hwnd, WM_START_APP, 0, 0);

	MSG msg;
	BOOL ret;
	// window eventlistener and dispatcher
	while ((ret = GetMessageW(&msg, NULL, 0, 0)) != 0) {
		if (ret == -1) exitError("invalid command");
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	return (int) msg.wParam;
}

void exitError(const char* context) {
	MessageBox(NULL, context, "Fatal error", MB_OK | MB_ICONERROR);
	ExitProcess(1);
}

void printConsole(HWND hEdit, char* text) {
	int len = GetWindowTextLengthA(hEdit);
	// move cursor to end of line
	SendMessageA(hEdit, EM_SETSEL, (WPARAM)len, (LPARAM)len);
	// insert new text
	SendMessageA(hEdit, EM_REPLACESEL, FALSE, (LPARAM)text);
}

LRESULT CALLBACK win_callback(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
		case WM_CREATE: {
			HINSTANCE hInst = ((LPCREATESTRUCTA) lp)->hInstance;
			hDarkBrush = CreateSolidBrush(WIN_BG_COLOR);
			hMonoFont = CreateFontA(
				-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN, WIN_FONT
      );

      // set dark mode
      // -ldwmapi
      BOOL dark = TRUE;
      DwmSetWindowAttribute(hwnd, IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

			// create multiline ro edit
      RECT rc;
      GetClientRect(hwnd, &rc);
      int width = rc.right - rc.left, height = rc.bottom - rc.top;
			hConsoleEdit = CreateWindowExA(
				WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        WIN_PADDING, WIN_PADDING, width-(WIN_PADDING*2)-60, height-(WIN_PADDING*2)-40,
        hwnd, (HMENU) IDC_CONSOLE_OUTPUT, hInst, NULL
			);

      // -luxtheme
      SetWindowTheme(hConsoleEdit, L"DarkMode_Explorer", NULL);

			// increase default text limit
			SendMessageA(hConsoleEdit, EM_SETLIMITTEXT, 0, 0);
			SendMessageA(hConsoleEdit, WM_SETFONT, (WPARAM) hMonoFont, TRUE);

      configureControls(hwnd, hInst, width, height);
			return 0;
		}

		case WM_SIZE: {
			int w = LOWORD(lp), h = HIWORD(lp);
			MoveWindow(hConsoleEdit, WIN_PADDING, WIN_PADDING, w-(WIN_PADDING*2), h-(WIN_PADDING*2)-BUTTON_HEIGHT-BUTTON_MARGIN, TRUE);
      resizeControls(hwnd, w, h);
			return 0;
		}
		
    case WM_DRAWITEM: {
      LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
      if (dis->CtlType == ODT_BUTTON) {
        BOOL pressed = (dis->itemState & ODS_SELECTED) != 0;
        COLORREF bg     = pressed ? BUTTON_PUSHED_COL : BUTTON_NORMAL_COL;
        COLORREF border = BUTTON_BORDER_COL;

        HBRUSH hBrush = CreateSolidBrush(bg);
        HPEN   hPen   = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ oldB  = SelectObject(dis->hDC, hBrush);
        HGDIOBJ oldP  = SelectObject(dis->hDC, hPen);

        RoundRect(dis->hDC, dis->rcItem.left, dis->rcItem.top,
                  dis->rcItem.right, dis->rcItem.bottom, 6, 6);

        SelectObject(dis->hDC, oldB);
        SelectObject(dis->hDC, oldP);
        DeleteObject(hBrush);
        DeleteObject(hPen);

        char text[64];
        GetWindowTextA(dis->hwndItem, text, sizeof(text));
        SetBkMode(dis->hDC, TRANSPARENT);
        SetTextColor(dis->hDC, BUTTON_TEXT_COL);
        DrawTextA(dis->hDC, text, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
      }
      break;
    }

		case WM_CTLCOLORSTATIC: {
			HDC hdc = (HDC) wp;
			HWND hCtrl = (HWND) lp;

			if (hCtrl == hConsoleEdit) {
				SetTextColor(hdc, WIN_FG_COLOR);
				SetBkColor(hdc, WIN_BG_COLOR);
				return (INT_PTR) hDarkBrush;
			}
			break;
		}

		case WM_START_APP: {
      PostMessageA(hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo("App initializing ... "));
			if (startApp(hwnd) != 0) 
        PostMessageA(hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logWarning("Launch failed !!!"));
			return 0;
		}

    case WM_COMMAND: {
      int trigger = LOWORD(wp);
      if (trigger >= IDC_BUTTON_BASE)
        controlCallback(hwnd, trigger);
      return 0;
    }

		case WM_APP_RUNTIME_ERROR: {
			char* text = (char*) lp;
			printConsole(hConsoleEdit, text);
			exitError("Runtime error exiting ...");
			return 0;
		}

		case WM_APP_MSG_LINE: {
			char *text = (char*)lp;
#if NDEBUG != 1
			FILE* f = fopen("debug.log", "a");
			fwrite(text, 1, strlen(text), f);
			fclose(f);
#endif
			printConsole(hConsoleEdit, text);
			free(text);
			return 0;
		}

		case WM_CLOSE: {
			int ans = MessageBox(hwnd, "Do your really wanna exit?", "exit", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
			if (ans == IDYES) {
        WINDOWPLACEMENT wp = { .length = sizeof(WINDOWPLACEMENT) };
        if (GetWindowPlacement(hwnd, &wp)) {
          if (wp.showCmd == SW_SHOWMINIMIZED)
            wp.showCmd = SW_SHOWNORMAL;

          // store config
          AppCache cache;
          loadCache(&cache);
          cache.wp = wp;
          storeCache(&cache);
        }

        // stop and close window
        stopApp();
        DestroyWindow(hwnd);
      }
      return 0;
    }

		case WM_DESTROY: {
      if (hMonoFont) DeleteObject(hMonoFont);
      if (hDarkBrush) DeleteObject(hDarkBrush);
      PostQuitMessage(0);
			return 0;
		}
	}
	return DefWindowProcA(hwnd, msg, wp, lp);	
}
