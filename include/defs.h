#pragma once

#include <windows.h>

#define NAME                          "winwebs"
#define CACHEFILE                     NAME".cache"
#define CONFIGFILE                    NAME".ini"

#define inititial_pos_x               10
#define inititial_pos_y               10
#define WIN_PADDING                   5
#define WIN_WIDTH                     720
#define WIN_HEIGHT                    480
#define WIN_FONT                      "Consolas"

#define MAIN_WIN_BG_COLOR             RGB(24, 24, 28)
#define WIN_BG_COLOR                  RGB(20, 20, 25)
#define WIN_FG_COLOR                  RGB(238, 237, 240)
#define BUTTON_PUSHED_COL             RGB(55, 55, 80)
#define BUTTON_NORMAL_COL             RGB(38, 38, 44)
#define BUTTON_BORDER_COL             RGB(70, 70, 78)
#define BUTTON_TEXT_COL               RGB(230, 230, 238)
#define IMMERSIVE_DARK_MODE           20

#define WM_APP_MSG_LINE               (WM_APP + 1)
#define WM_START_APP                  (WM_APP + 2)
#define WM_APP_RUNTIME_ERROR          (WM_APP + 3)

#define STOP_BTN                      "Stop"
#define RESTART_BTN                   "Restart"
#define OPEN_CFG_BTN                  "Open Config"
#define DOCUMENTATION_BTN             "Github"
#define EXIT_BTN                      "Exit"
#define OPEN_PAGE_BTN                 "Visit Site"
#define DOC_LINK                      "https://github.com/Alpinine99/windows-gui-c-webserver"

#define APP_CACHE_MAGIC               0x2f33d
#define APP_CACHE_VERSION             2

// default configs
#define DEFAULT_PORT                  6200
#define DEFAULT_BIND_ADDRESS          "127.0.0.1"
#define DEFAULT_SERVER_NAME           "local-file-server"
#define DEFAULT_SERVE_PATH            "www"
#define DEFAULT_MAX_UPLOAD_SIZE       "50M"		// 10M, 10G, 10K
#define DEFAULT_UPLOAD_ROUTES         "/uploads,/media" // comma separated relative to DEFAULT_SERVE_PATH
#define DEFAULT_ERROR_PAGE_TEMPLATE   DEFAULT_SERVE_PATH"\\error.html"
#define DEFAULT_MAX_THREADS           4
#define DEFAULT_SOCK_TIMEOUT_S        5

#define MAX_SERVER_NAME_LEN           30
#define MAX_THREAD_COUNT              1000
#define MAX_HEADER_LEN                1024
#define SHARE_CHUNK_SIZE              1024 * 32

// config keys
#define KEY_PORT                      "PORT="
#define KEY_BIND_ADDRESS              "BIND="
#define KEY_SERVER_NAME               "NAME="
#define KEY_PATH                      "PATH="
#define KEY_MAX_UPLOAD_SIZE           "MAX_UPLOAD_SIZE="
#define KEY_UPLOAD_ROUTES             "UPLOAD_ROUTES="
#define KEY_MAX_THREADS               "MAX_THREADS="
#define KEY_SOCKET_TIMEOUT_S          "KEEP_ALIVE="
#define KEY_ERROR_PAGE_TEMPLATE       "ERROR_PAGE_TEMPLATE="

#define HTTP_CODE_PLACEHOLDER         "${code}"
#define HTTP_ERROR_PLACEHOLDER        "${error}"

// tags
#define INFO_TAG                      "INFO  "
#define DEBUG_TAG                     "DEBUG "
#define ERROR_TAG                     "ERROR "
#define WARNING_TAG                   "WARN  "

//flags
#define FLAG_HELP                     "--help"
#define FLAG_PORT                     "--port"
#define FLAG_BIND                     "--bind"
#define FLAG_PATH                     "--dir"
#define FLAG_NAME                     "--name"
