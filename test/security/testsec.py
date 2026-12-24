import socket, os


server = ("localhost", 6200)

def barner(text: str):
	columns, _ = os.get_terminal_size()
	print("-" * columns)
	print((" " * (columns//2-len(text)//2)) + text)
	print("-" * columns)


# path escape test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("path escape test")
	s.connect(server)
	# ../src/app.c
	s.sendall("GET /%2e%2e%2fsrc%2fapp.c HTTP/1.1\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n\n")

# nbytes test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("n bytes test")
	s.connect(server)
	s.sendall("GET /test.txt HTTP/1.1\r\n\r\n".encode("utf-8"))
	received = 0
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		received += len(data)

	print(f"received: {received} including header\n")

# unsupported request
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("unsupported request test")
	s.connect(server)
	s.sendall("POST / HTTP/1.1\r\n\r\nname=ali\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# uri decoding
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("uri decoding test")
	s.connect(server)
	s.sendall("GET /hello%20mate.txt HTTP/1.1\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# malformated uri
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("malformated uri test")
	s.connect(server)
	s.sendall("GET /file%2G.html HTTP/1.1\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# partial download
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("partial download test")
	s.connect(server)
	s.sendall("GET /hello%20mate.txt HTTP/1.1\r\nHost: localhost:8080\r\nRange: bytes=0-\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# head partial test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("head partial test")
	s.connect(server)
	s.sendall("HEAD /hello%20mate.txt HTTP/1.1\r\nHost: localhost:8080\r\nRange: bytes=0-\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# head not found test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("head not found test")
	s.connect(server)
	s.sendall("HEAD /invalid-file.md HTTP/1.1\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# not modified test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("not modified test")
	s.connect(server)
	s.sendall("GET /hello%20mate.txt HTTP/1.1\r\nHost: localhost:8080\r\nIf-None-Match: *\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# not modified test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("not modified legacy test")
	s.connect(server)
	s.sendall("GET /hello%20mate.txt HTTP/1.1\r\nHost: localhost:8080\r\nIf-None-Match: \"old-etag-111\", W/\"6b26913f-65\"\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# not modified if-modified-since test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("not modified if-modified-since test")
	s.connect(server)
	s.sendall("GET /hello%20mate.txt HTTP/1.1\r\nHost: localhost:8080\r\nIf-Modified-Since: Sat, 19 Dec 2026 14:14:20 GMT\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# options * test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("options * test")
	s.connect(server)
	s.sendall("OPTIONS * HTTP/1.1\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# options / test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("options / test")
	s.connect(server)
	s.sendall("OPTIONS /test.txt HTTP/1.1\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# options /uploads test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("options /uploads test")
	s.connect(server)
	s.sendall("OPTIONS /uploads HTTP/1.1\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# options cors security test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("options cors test")
	s.connect(server)
	s.sendall("OPTIONS /test.txt HTTP/1.1\r\nHost: localhost:8080\r\nOrigin: http://localhost:3000\r\nAccess-Control-Request-Method: GET\r\nAccess-Control-Request-Headers: If-None-Match\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# put nonexistance test
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("invalid dir put test")
	s.connect(server)
	s.sendall("PUT /uploads/media/images/img.jpg HTTP/1.1\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# put trailing slash
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
    barner("trailing / put test")
    s.connect(server)
    s.sendall("PUT /uploads/media/images/img.jpg/ HTTP/1.1\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
    while True:
        data = s.recv(1024)
        if len(data) <= 0: break
        print(data.decode("utf-8"), flush=True, end="")

    print("\n")


# put missing content len
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
	barner("missing content len put test")
	s.connect(server)
	s.sendall("PUT /uploads/media/image HTTP/1.1\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
	while True:
		data = s.recv(1024)
		if len(data) <= 0: break
		print(data.decode("utf-8"), flush=True, end="")

	print("\n")


# put content too large
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
    barner("content len too large put test")
    s.connect(server)
    s.sendall(f"PUT /uploads/media/image HTTP/1.1\r\nContent-Length: {1024 * 1024 * 1024}\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
    while True:
        data = s.recv(1024)
        if len(data) <= 0: break
        print(data.decode("utf-8"), flush=True, end="")

    print("\n")


# put invalid file name
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
    barner("invalid file name put test")
    s.connect(server)
    string = "This is a test file for validity of the server file name"
    s.sendall(f"PUT /uploads/media/con.txt HTTP/1.1\r\nContent-Length: {len(string)}\r\nHost: localhost:8080\r\n\r\n{string}".encode("utf-8"))
    while True:
        data = s.recv(1024)
        if len(data) <= 0: break
        print(data.decode("utf-8"), flush=True, end="")

    print("\n")


# put timeout
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
    barner("timeout put test")
    s.connect(server)
    string = "This is a test file for validity of the server file name"
    s.sendall(f"PUT /uploads/media/file.txt HTTP/1.1\r\nContent-Length: {len(string)}\r\nHost: localhost:8080\r\n\r\n".encode("utf-8"))
    while True:
        data = s.recv(1024)
        if len(data) <= 0: break
        print(data.decode("utf-8"), flush=True, end="")

    print("\n")


# put escape
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
    barner("escape put test")
    s.connect(server)
    page = "<h1>You have been pawned mate</h1>"
    s.sendall(f"PUT /uploads/../pawned.html HTTP/1.1\r\nContent-Length: {len(page)}\r\nHost: localhost:8080\r\n\r\n{page}".encode("utf-8"))
    while True:
        data = s.recv(1024)
        if len(data) <= 0: break
        print(data.decode("utf-8"), flush=True, end="")

    print("\n")
