import socket

server = ("localhost", 6200)

# path escape test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	s.connect(server)
	s.sendall("GET ../src/app.c HTTP/1.1\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n\n")


# nbytes test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	s.connect(server)
	s.sendall("GET /test.txt HTTP/1.1\r\n\r\n".encode("utf-8"))
	received = 0
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		received += len(data)

	print(f"received: {received} including header")

