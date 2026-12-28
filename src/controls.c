#include <stdio.h>


#include <cache-config.h>
#include <formatter.h>
#include <controls.h>
#include <defs.h>
#include <app.h>

#include <windows.h>
#include <shellapi.h>


static const char* buttons[] = {
  OPEN_PAGE_BTN, STOP_BTN, RESTART_BTN, OPEN_CFG_BTN, DOCUMENTATION_BTN, EXIT_BTN
};


void configureControls(HWND hwnd, HINSTANCE hInst, int width, int height) {
  size_t count = sizeof(buttons) / sizeof(buttons[0]);
  int base = width - 10 - (count * (int) (BUTTON_WIDTH + BUTTON_MARGIN));
  for (size_t i=0; i<count; i++) {
    int x = base + WIN_PADDING + (int)i * (BUTTON_WIDTH + BUTTON_MARGIN);
    CreateWindowA(
      "BUTTON", buttons[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
      x, height - BUTTON_HEIGHT - WIN_PADDING - BUTTON_MARGIN,
      BUTTON_WIDTH, BUTTON_HEIGHT, hwnd,
      (HMENU) (INT_PTR) (IDC_BUTTON_BASE + i), hInst, NULL
    );
  }
}

void resizeControls(HWND hwnd, int width, int height) {
  size_t count = sizeof(buttons) / sizeof(buttons[0]);
  HDWP hdwp = BeginDeferWindowPos((int) count);
  int y = height - BUTTON_HEIGHT - WIN_PADDING;
  int base = width - 10 - (count * (int) (BUTTON_WIDTH + BUTTON_MARGIN));

  for (size_t i=0; i<count; i++) {
    int x = base + WIN_PADDING + BUTTON_MARGIN + (int)i * (BUTTON_WIDTH + BUTTON_MARGIN);
    HWND hBtn = GetDlgItem(hwnd, (int) (IDC_BUTTON_BASE + i));
    if (hdwp && hBtn)
      hdwp = DeferWindowPos(hdwp, hBtn, NULL, x, y, BUTTON_WIDTH, BUTTON_HEIGHT, SWP_NOZORDER);
  }
  if (hdwp) EndDeferWindowPos(hdwp);
}

void controlCallback(HWND hwnd, int trigger) {
  char status[256] = {0};
  size_t count = sizeof(buttons) / sizeof(buttons[0]);
  int index = trigger - IDC_BUTTON_BASE;
  if (index >= (int) count) {
    snprintf(status, sizeof(status), "Unregister key !!!");
    goto log_command;
  }
  const char* button = buttons[index];
  // snprintf(status, sizeof(status), "Button pressed: %s", button);

  if (strcmp(button, OPEN_PAGE_BTN) == 0) {
    char url[16 + 15];
    if (getUrl(url, sizeof(url)-1) == 0) {
      HINSTANCE rc = ShellExecuteA(hwnd, "open", url, NULL, NULL, SW_SHOWNORMAL);
      if ((INT_PTR) rc <= 32) snprintf(status, sizeof(status), "failed to open browser, visit: %s", url);
      else snprintf(status, sizeof(status), "Opening page ...");
    } else snprintf(status, sizeof(status), "Server not running !!!");
  } else if (strcmp(button, EXIT_BTN) == 0) {
    snprintf(status, sizeof(status), "Confirm Exit ...");
    PostMessageA(hwnd, WM_CLOSE, 0, 0);
  } else if (strcmp(button, DOCUMENTATION_BTN) == 0) {
    HINSTANCE rc = ShellExecuteA(hwnd, "open", DOC_LINK, NULL, NULL, SW_SHOWNORMAL);
    if ((INT_PTR) rc <= 32) snprintf(status, sizeof(status), "failed to open browser, visit: " DOC_LINK);
    else snprintf(status, sizeof(status), "Opening documetation ...");
  } else if (strcmp(button, OPEN_CFG_BTN) == 0) {
    char cfgpath[MAX_PATH] = {0};
    if (appDir(cfgpath, sizeof(cfgpath)-strlen(CONFIGFILE)-2) != 0) {
      snprintf(status, sizeof(status), "Open file at C:\\User\\<username>\\." NAME "\\" CONFIGFILE);
      goto log_command;
    }
    snprintf(cfgpath+strlen(cfgpath), sizeof(cfgpath), "\\" CONFIGFILE);
    if (GetFileAttributesA(cfgpath) == INVALID_FILE_ATTRIBUTES) {
      snprintf(status, sizeof(status), "configuration file: %.100s not found, restart to generate one", cfgpath);
      goto log_command;
    }

    if ((INT_PTR) ShellExecuteA(hwnd, "open", cfgpath, NULL, NULL, SW_SHOWNORMAL) <= 32 &&
        (INT_PTR) ShellExecuteA(hwnd, "open", "notepad.exe", cfgpath, NULL, SW_SHOWNORMAL) <= 32)
      snprintf(status, sizeof(status), "failed to open editor, open: %.100s", cfgpath);
    else snprintf(status, sizeof(status), "Opening configuration file ...");
  } else if (strcmp(button, RESTART_BTN) == 0) {
    stopApp();
    if (startApp(hwnd) != 0) snprintf(status, sizeof(status), "Failed to restart, confirm config then restart");
    else snprintf(status, sizeof(status), "Server restarted");
  } else if (strcmp(button, STOP_BTN) == 0) {
    if (stopApp() != 0) snprintf(status, sizeof(status), "Server not running");
    else snprintf(status, sizeof(status), "Server closed");
  }


log_command:
	PostMessageA(hwnd, WM_APP_MSG_LINE, 0, (LPARAM)logInfo(status));
}
