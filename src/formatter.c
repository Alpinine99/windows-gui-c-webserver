#include <app.h>

char* timestamp(void) {
	time_t now = time(NULL);
	struct tm *local = localtime(&now);
	char* ts = (char*) malloc(32);
	if (local) strftime(ts, 32, "%d/%m/%y %H:%M:%S", local);
	return ts;
}

char* error(char* context) {
	char* ts = timestamp();
	char* s = (char*) malloc(256 + 128);
	snprintf(s, 256 + 128, "%s " ERROR_TAG "ERROR: %s, use " FLAG_HELP " flag for help\r\n", ts, context);
	free(ts);
	return s;
}

char* logInfo(char* context) {
	char* ts = timestamp();
	char* s = (char*) malloc(256 + 128);
	snprintf(s, 256 + 128, "%s " INFO_TAG "%s\r\n", ts, context);
	free(ts);
	return s;
}

char* logWarning(char* context) {
	char* ts = timestamp();
	char* s = (char*) malloc(256 + 128);
	snprintf(s, 256 + 128, "%s " WARNING_TAG "%s\r\n", ts, context);
	free(ts);
	return s;
}

char* runtimeError(char* context) {
	char* ts = timestamp();
	char* s = (char*) malloc(256 + 128);
	snprintf(s, 256 + 128, "%s " ERROR_TAG "RUNTIME ERROR: %s\r\n", ts, context);
	free(ts);
	return s;
}

char* configSuccessful(char* context) {
	char* ts = timestamp();
	char* s = (char*) malloc(256 + 128);
	snprintf(s, 256 + 128, "%s " INFO_TAG "config loaded %s\r\n", ts, context);
	free(ts);
	return s;
}

char* helpPage(void) {
	char* help = (char*) malloc(1024);

	snprintf(help, 1024,	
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
	return help;
}

