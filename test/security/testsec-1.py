import requests, os

BASE = "http://localhost:6200"

paths = [
    "/%2e%2e%2fsrc%2fapp.c", "/test.txt", "/hello%20mate.txt"
]

def barner(text: str):
	columns, _ = os.get_terminal_size()
	print("-" * columns)
	print((" " * (columns//2-len(text)//2)) + text)
	print("-" * columns)

for path in paths:
    barner(f"GET {path}")
    resp = requests.get(f"{BASE}{path}")
    print(f"{'='*10} Header {'='*10}")
    for key, val in zip(resp.headers.keys(), resp.headers.values()):
        print(f"{key:<15}: {val}")

    print(f"\nContent-Length={len(resp.content)}\n")
