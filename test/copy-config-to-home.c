#include <stdio.h>
#include <shlobj.h>
#include <windows.h>

int getUserConfigPath(char *outpath, size_t size, const char *defaultcfgpath);

int main(void) {
  char cfgpath[MAX_PATH] = {0};
  getUserConfigPath(cfgpath, sizeof(cfgpath), NULL);

  printf("cfgpath=%s\n", cfgpath);
  return 0;
}

int getUserConfigPath(char *outpath, size_t size, const char *defaultcfgpath) {
  char homedir[MAX_PATH-30], appdir[MAX_PATH];

  // get user home
  if (FAILED(SHGetFolderPathA(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, homedir))) {
    // fallback to env
    const char *envhome = getenv("USERPROFILE");
    if (!envhome) return 1;
    snprintf(homedir, sizeof(homedir), "%s", envhome);
  }

  // build appdir
  snprintf(appdir, sizeof(appdir), "%s\\.server", homedir);
  CreateDirectoryA(appdir, NULL);

  // create config file
  snprintf(outpath, size, "%s\\config.conf", appdir);

  // copy defaults
  if (GetFileAttributesA(outpath) == INVALID_FILE_ATTRIBUTES && defaultcfgpath != NULL) {
    CopyFileA(defaultcfgpath, outpath, TRUE);
  }
  return 0;
}
