import socket
import sys

HOST = "127.0.0.1"
PORT = 6200
WRITABLE_PREFIX = "/uploads"
READONLY_PATH = "/index.html"  # Change to "/" if index.html is not present

PASSED = 0
FAILED = 0


def raw_exchange(payload: bytes, timeout: float = 3.0) -> bytes:
    """Sends a raw HTTP request and reads the full response."""
    with socket.create_connection((HOST, PORT), timeout=timeout) as s:
        s.settimeout(timeout)
        s.sendall(payload)
        chunks = []
        while True:
            try:
                data = s.recv(4096)
                if not data:
                    break
                chunks.append(data)
            except socket.timeout:
                break
        return b"".join(chunks)


def parse_response(raw: bytes):
    """Splits raw HTTP bytes into (version, status_code, headers_dict, body_bytes)."""
    if b"\r\n\r\n" not in raw:
        raise ValueError(f"Invalid/incomplete HTTP response: {raw!r}")
    head, body = raw.split(b"\r\n\r\n", 1)
    lines = head.decode("latin-1").split("\r\n")
    parts = lines[0].split(" ", 2)
    version = parts[0]
    code = int(parts[1])
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            k, v = line.split(":", 1)
            headers[k.strip().lower()] = v.strip()
    return version, code, headers, body


def run_test(name: str, fn):
    global PASSED, FAILED
    try:
        fn()
        print(f"[PASS] {name}")
        PASSED += 1
    except AssertionError as e:
        print(f"[FAIL] {name} -> {e}")
        FAILED += 1
    except Exception as e:
        print(f"[ERR ] {name} -> {type(e).__name__}: {e}")
        FAILED += 1


# ==============================================================================
# 1. OPTIONS (Global * and Route-Specific)
# ==============================================================================
def test_options():
    # Global OPTIONS *
    _, code_star, hdr_star, body_star = parse_response(
        raw_exchange(b"OPTIONS * HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n")
    )
    assert code_star in (200, 204), f"OPTIONS * expected 200/204, got {code_star}"
    assert "allow" in hdr_star, "OPTIONS * missing Allow header"
    assert len(body_star) == 0, "OPTIONS * body must be empty"

    # Writable route OPTIONS
    _, code_up, hdr_up, _ = parse_response(
        raw_exchange(f"OPTIONS {WRITABLE_PREFIX}/sample.txt HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    )
    assert code_up in (200, 204, 404), f"OPTIONS on {WRITABLE_PREFIX} got {code_up}"
    if code_up in (200, 204):
        allow_up = hdr_up.get("allow", "").upper()
        for m in ("GET", "HEAD", "OPTIONS", "PUT", "PATCH", "DELETE"):
            assert m in allow_up, f"Expected {m} in Allow header for writable path, got: {allow_up}"

    # Read-only route OPTIONS
    _, code_ro, hdr_ro, _ = parse_response(
        raw_exchange(f"OPTIONS {READONLY_PATH} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    )
    assert code_ro in (200, 204), f"OPTIONS on {READONLY_PATH} got {code_ro}"
    allow_ro = hdr_ro.get("allow", "").upper()
    for forbidden in ("PUT", "PATCH", "DELETE"):
        assert forbidden not in allow_ro, f"Read-only Allow header should not advertise {forbidden}: {allow_ro}"


# ==============================================================================
# 2. PUT (Create, Overwrite, If-None-Match 412, Read-Only Rejection)
# ==============================================================================
def test_put():
    target = f"{WRITABLE_PREFIX}/test_put.txt"
    # Ensure clean slate
    raw_exchange(f"DELETE {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())

    # Create new file -> 201 Created (or 200)
    body1 = b"Hello There"
    req1 = (
        f"PUT {target} HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Type: text/plain\r\n"
        f"Content-Length: {len(body1)}\r\n"
        f"Connection: close\r\n\r\n"
    ).encode() + body1
    _, code1, _, _ = parse_response(raw_exchange(req1))
    assert code1 in (200, 201), f"PUT create expected 201/200, got {code1}"

    # PUT with If-None-Match: * when file already exists -> 412 Precondition Failed
    req_inm = (
        f"PUT {target} HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Type: text/plain\r\n"
        f"If-None-Match: *\r\n"
        f"Content-Length: {len(body1)}\r\n"
        f"Connection: close\r\n\r\n"
    ).encode() + body1
    _, code_inm, _, _ = parse_response(raw_exchange(req_inm))
    assert code_inm == 412, f"PUT with If-None-Match: * on existing file expected 412, got {code_inm}"

    # Overwrite existing file -> 200 OK or 204 No Content
    body2 = b"Hello World"
    req2 = (
        f"PUT {target} HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Type: text/plain\r\n"
        f"Content-Length: {len(body2)}\r\n"
        f"Connection: close\r\n\r\n"
    ).encode() + body2
    _, code2, _, _ = parse_response(raw_exchange(req2))
    assert code2 in (200, 204), f"PUT overwrite expected 200/204, got {code2}"

    # PUT on read-only route -> 405 Method Not Allowed (or 403)
    req_ro = (
        f"PUT {READONLY_PATH} HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Length: 4\r\n"
        f"Connection: close\r\n\r\ntest"
    ).encode()
    _, code_ro, hdr_ro, _ = parse_response(raw_exchange(req_ro))
    assert code_ro in (403, 405), f"PUT on read-only path expected 405/403, got {code_ro}"
    if code_ro == 405:
        assert "allow" in hdr_ro, "405 response must include Allow header"


# ==============================================================================
# 3. GET & HEAD (Body, Headers, Conditional 304)
# ==============================================================================
def test_get_and_head():
    target = f"{WRITABLE_PREFIX}/test_put.txt"

    # GET
    _, code_get, hdr_get, body_get = parse_response(
        raw_exchange(f"GET {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    )
    assert code_get == 200, f"GET expected 200, got {code_get}"
    assert body_get == b"Hello World", f"GET body mismatch: {body_get!r}"
    assert int(hdr_get.get("content-length", -1)) == len(body_get), "GET Content-Length mismatch"

    # HEAD (identical headers, 0 body bytes)
    _, code_head, hdr_head, body_head = parse_response(
        raw_exchange(f"HEAD {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    )
    assert code_head == 200, f"HEAD expected 200, got {code_head}"
    assert len(body_head) == 0, f"HEAD must not send body, got {len(body_head)} bytes"
    assert int(hdr_head.get("content-length", -1)) == len(body_get), "HEAD Content-Length mismatch"

    # Conditional GET with If-None-Match -> 304 Not Modified
    etag = hdr_get.get("etag")
    if etag:
        _, code_304, _, body_304 = parse_response(
            raw_exchange(
                f"GET {target} HTTP/1.1\r\nHost: localhost\r\nIf-None-Match: {etag}\r\nConnection: close\r\n\r\n".encode()
            )
        )
        assert code_304 == 304, f"Conditional GET expected 304, got {code_304}"
        assert len(body_304) == 0, "304 response must have empty body"


# ==============================================================================
# 4. PATCH (Byte-Range Update, 415 Media Type, If-None-Match 412, 404, 416)
# ==============================================================================
def test_patch():
    target = f"{WRITABLE_PREFIX}/test_patch.txt"

    # Seed file with "Hello There" (11 bytes)
    seed = b"Hello There"
    raw_exchange(
        (
            f"PUT {target} HTTP/1.1\r\n"
            f"Host: localhost\r\n"
            f"Content-Length: {len(seed)}\r\n"
            f"Connection: close\r\n\r\n"
        ).encode() + seed
    )

    # Fetch current ETag
    _, _, hdr_seed, _ = parse_response(
        raw_exchange(f"HEAD {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    )
    etag = hdr_seed.get("etag", "")

    # 4a. Unsupported Content-Type -> 415 Unsupported Media Type + Accept-Patch
    bad_ct = (
        f"PATCH {target} HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Type: application/json-patch+json\r\n"
        f"Content-Length: 2\r\n"
        f"Connection: close\r\n\r\n[]"
    ).encode()
    _, code_415, hdr_415, _ = parse_response(raw_exchange(bad_ct))
    assert code_415 == 415, f"PATCH bad Content-Type expected 415, got {code_415}"
    assert "accept-patch" in hdr_415, "415 response must include Accept-Patch header"

    # 4b. Matching If-None-Match -> 412 Precondition Failed
    if etag:
        inm_match_req = (
            f"PATCH {target} HTTP/1.1\r\n"
            f"Host: localhost\r\n"
            f"Content-Type: application/octet-stream\r\n"
            f"Content-Range: bytes 6-10/11\r\n"
            f"If-None-Match: {etag}\r\n"
            f"Content-Length: 5\r\n"
            f"Connection: close\r\n\r\nWorld"
        ).encode()
        _, code_412, _, _ = parse_response(raw_exchange(inm_match_req))
        assert code_412 == 412, f"PATCH matching If-None-Match expected 412, got {code_412}"

    # 4c. Valid Byte-Range PATCH with non-matching If-None-Match ("There" -> "World") -> 200 or 204
    valid_patch = (
        f"PATCH {target} HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Type: application/octet-stream\r\n"
        f"Content-Range: bytes 6-10/11\r\n"
        f"If-None-Match: \"non-matching-etag\"\r\n"
        f"Content-Length: 5\r\n"
        f"Connection: close\r\n\r\nWorld"
    ).encode()
    _, code_ok, _, _ = parse_response(raw_exchange(valid_patch))
    assert code_ok in (200, 204), f"Valid PATCH expected 200/204, got {code_ok}"

    # Verify patched content via GET
    _, _, _, patched_body = parse_response(
        raw_exchange(f"GET {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    )
    assert patched_body == b"Hello World", f"Expected b'Hello World' after PATCH, got {patched_body!r}"

    # 4d. Out-of-bounds offset -> 416 Range Not Satisfiable (or 400/409)
    oob_patch = (
        f"PATCH {target} HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Type: application/octet-stream\r\n"
        f"Content-Range: bytes 50-54/55\r\n"
        f"Content-Length: 5\r\n"
        f"Connection: close\r\n\r\nWorld"
    ).encode()
    _, code_oob, _, _ = parse_response(raw_exchange(oob_patch))
    assert code_oob in (400, 409, 416), f"Out-of-bounds PATCH expected 416/409/400, got {code_oob}"

    # 4e. PATCH non-existent file -> 404 Not Found
    missing_patch = (
        f"PATCH {WRITABLE_PREFIX}/does_not_exist_patch.txt HTTP/1.1\r\n"
        f"Host: localhost\r\n"
        f"Content-Type: application/octet-stream\r\n"
        f"Content-Range: bytes 0-4/5\r\n"
        f"Content-Length: 5\r\n"
        f"Connection: close\r\n\r\nHello"
    ).encode()
    _, code_404, _, _ = parse_response(raw_exchange(missing_patch))
    assert code_404 == 404, f"PATCH missing file expected 404, got {code_404}"


# ==============================================================================
# 5. DELETE (Conditionals, 204 No Content, 404 on Second Delete, Read-Only)
# ==============================================================================
def test_delete():
    for fname in ("test_put.txt", "test_patch.txt"):
        target = f"{WRITABLE_PREFIX}/{fname}"
        _, _, hdr, _ = parse_response(
            raw_exchange(f"HEAD {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
        )
        etag = hdr.get("etag", "")

        # If-None-Match matching current ETag -> 412 Precondition Failed
        if etag:
            _, code_inm, _, _ = parse_response(
                raw_exchange(
                    f"DELETE {target} HTTP/1.1\r\nHost: localhost\r\nIf-None-Match: {etag}\r\nConnection: close\r\n\r\n".encode()
                )
            )
            assert code_inm == 412, f"DELETE with matching If-None-Match expected 412, got {code_inm}"

        # Valid DELETE -> 204 No Content (empty body)
        _, code_del, _, body_del = parse_response(
            raw_exchange(f"DELETE {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
        )
        assert code_del == 204, f"DELETE expected 204, got {code_del}"
        assert len(body_del) == 0, "DELETE 204 response must have empty body"

        # Second DELETE -> 404 Not Found
        _, code_404, _, _ = parse_response(
            raw_exchange(f"DELETE {target} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
        )
        assert code_404 == 404, f"Second DELETE expected 404, got {code_404}"

    # DELETE on read-only path -> 405 (or 403)
    _, code_ro, _, _ = parse_response(
        raw_exchange(f"DELETE {READONLY_PATH} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
    )
    assert code_ro in (403, 405), f"DELETE on read-only path expected 405/403, got {code_ro}"


# ==============================================================================
# 6. UNIMPLEMENTED METHODS (POST, TRACE, CONNECT, BREW -> 501 or 405)
# ==============================================================================
def test_unimplemented_methods():
    for method in ("POST", "TRACE", "CONNECT", "BREW"):
        req = (
            f"{method} {WRITABLE_PREFIX}/anything.txt HTTP/1.1\r\n"
            f"Host: localhost\r\n"
            f"Content-Length: 0\r\n"
            f"Connection: close\r\n\r\n"
        ).encode()
        _, code, _, _ = parse_response(raw_exchange(req))
        assert code in (405, 501), f"Unimplemented method {method} expected 501 or 405, got {code}"


if __name__ == "__main__":
    print(f"Testing HTTP methods on {HOST}:{PORT} (writable prefix: {WRITABLE_PREFIX})\n")
    tests = [
        ("OPTIONS (*, /uploads, read-only)", test_options),
        ("PUT (201 create, 412 If-None-Match, 200/204 overwrite, 405 read-only)", test_put),
        ("GET & HEAD (200, empty HEAD body, 304 ETag)", test_get_and_head),
        ("PATCH (byte-range, 415, 412 If-None-Match, 416, 404)", test_patch),
        ("DELETE (412 If-None-Match, 204, 404 repeat, 405 read-only)", test_delete),
        ("Unimplemented methods (POST, TRACE, CONNECT, BREW -> 501/405)", test_unimplemented_methods),
    ]
    for label, func in tests:
        run_test(label, func)

    print(f"\nResults: {PASSED} passed, {FAILED} failed")
    sys.exit(1 if FAILED else 0)
