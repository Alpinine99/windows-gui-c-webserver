#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <time.h>


int main(void) {
	WSADATA wsa;
	SOCKET server = INVALID_SOCKET;

	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
		perror("WSAStartup failed");
		return 1;
	}

	server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (server == INVALID_SOCKET) {
		perror("socket failed");
		WSACleanup();
		return 1;
	}
	printf("socket created\n");
	
	// socket address
	struct sockaddr_in addr = {0};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(9090);
	// addr.sin_addr.s_addr = htonl(INADDR_ANY);
	InetPtonA(AF_INET, "127.0.0.1", &addr.sin_addr);

	// bind address
	if (bind(server, (struct sockaddr*) &addr, sizeof(addr)) == SOCKET_ERROR) {
		perror("socket bind error");
		goto cleanup_error;
	}

	// listen for connections
	if (listen(server, 5) == SOCKET_ERROR) {
		perror("socket listen error");
		goto cleanup_error;
	}
		
	printf("listening on http://127.0.0.1:9090\n");
	
	while (true) {
		struct sockaddr_in caddr = {0};
		socklen_t slen = sizeof(caddr);
		SOCKET client = accept(server, (struct sockaddr*) &caddr, &slen);
		if (client == INVALID_SOCKET) {
			perror("client connection failure");
			continue;
		}
		char ip[INET_ADDRSTRLEN] = {0};
		// InetNtopA(INT Family, LPCVOID pAddr, LPSTR pStringBuf, size_t StringBufSize);
		InetNtopA(AF_INET, &addr.sin_addr, ip, sizeof(ip));
		printf("new connection %s:%d\n", ip, ntohs(caddr.sin_port));

		char* request = (char*) malloc(1024);
		int n = recv(client, request, 1023, 0);
		request[n] = '\0';
		printf("request=%s\n", request);
		free(request);

		char response[] = "<h1><strong>Hello</strong>, This is a test server</h1>\r\n";
		n = send(client, response, sizeof(response), 0);
		if (n == SOCKET_ERROR) {
			perror("send error");
		}

		closesocket(client);
	}

	closesocket(server);
	WSACleanup();
	return 0;

cleanup_error:
	closesocket(server);
	WSACleanup();
	return 1;
}

