#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#include <formatter.h>
#include <defs.h>


char* timestamp(void) {
	time_t now = time(NULL);
	struct tm local;
	char ts[32] = {0};
	if (localtime_s(&local, &now) == 0) strftime(ts, sizeof(ts), "%d/%m/%y %H:%M:%S", &local);
	return strdup(ts);
}

char* error(const char ctx[]) {
	char* ts = timestamp();
	char s[strlen(ctx) + 128];
	snprintf(s, sizeof(s)-1, "%s " ERROR_TAG "%s\r\n  Use " FLAG_HELP " flag for help\r\n", ts, ctx);
	free(ts);
	return strdup(s);
}

char* logInfo(const char ctx[]) {
	char* ts = timestamp();
	char s[strlen(ctx) + 128];
	snprintf(s, sizeof(s)-1, "%s " INFO_TAG "%s\r\n", ts, ctx);
	free(ts);
	return strdup(s);
}

char* logWarning(const char ctx[]) {
	char* ts = timestamp();
	char s[strlen(ctx) + 128];
	snprintf(s, sizeof(s)-1, "%s " WARNING_TAG "%s\r\n", ts, ctx);
	free(ts);
	return strdup(s);
}

char* runtimeError(const char ctx[]) {
	char* ts = timestamp();
	char s[strlen(ctx) + 128];
	snprintf(s, sizeof(s)-1, "%s " ERROR_TAG "RUNTIME ERROR: %s\r\n", ts, ctx);
	free(ts);
	return strdup(s);
}

char* configSuccessful(const char ctx[]) {
	char* ts = timestamp();
	char s[strlen(ctx) + 128];
	snprintf(s, sizeof(s)-1, "%s " INFO_TAG "config loaded %s\r\n", ts, ctx);
	free(ts);
	return strdup(s);
}

char* helpPage(void) {
	char help[1024] = {0};

	snprintf(help, sizeof(help)-1,	
		"USAGE:\r\n"
		"  " NAME " [OPTIONS]\r\n"
		"DESCRIPTION:\r\n"
		"  This is a simple implementation of a windows web server\r\n"
		"OPTIONS:\r\n"
		"  " FLAG_HELP "                           # print help\r\n"
		"  " FLAG_PORT " <port>                    # passing the server port\r\n"
		"  " FLAG_BIND " <127.0.0.1|0.0.0.0>       # binding address\r\n"
		"  " FLAG_PATH " \"C:\\\\path\\to\\files\"         # web files root\r\n"
		"  " FLAG_NAME " \"server name\"             # set server name of maximum length: %d\r\n", MAX_SERVER_NAME_LEN
	);
	return strdup(help);
}
