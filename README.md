# Winwebs

A small Windows web server with a native GUI, written in C. It shares static files on your computer or local network.

## Features

- GET, HEAD, OPTIONS, PUT, PATCH and DELETE
- ETag and Last-Modified caching, and byte-range requests
- Upload folders: only these accept changes
- Drag-and-drop upload page and a method playground
- Settings file and command-line flags
- Installer with an optional firewall rule

## Install

Run the installer, start Winwebs and press **Visit Site**. The site opens at `http://127.0.0.1:6200` by default.

## Build from source

You need [MSYS2](https://www.msys2.org/). In the **UCRT64** shell:

```sh
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-lld make
make
```

The program is written to `build/winwebs.exe`. On first run it copies the `www` folder beside the executable to your user folder, so prepare it first:

```sh
cp -r install/www build/
mkdir -p build/www/uploads build/www/media
make run
```

## Configuration

Settings are in `%USERPROFILE%\.winwebs\winwebs.ini`. Restart after editing.

| Key | Default | Meaning |
|---|---|---|
| `PORT` | `6200` | Listening port |
| `BIND` | `127.0.0.1` | `0.0.0.0` allows your network |
| `PATH` | `.winwebs\www` in your user folder | Web root |
| `NAME` | `local-file-server` | Server header |
| `UPLOAD_ROUTES` | `/uploads,/media` | Folders that accept changes |
| `MAX_UPLOAD_SIZE` | `50M` | Limit per upload |
| `MAX_THREADS` | `4` | Concurrent workers |
| `KEEP_ALIVE` | `5` | Read timeout in seconds |
| `ERROR_PAGE_TEMPLATE` | `www\error.html` | Custom error page |

```sh
winwebs --port 8080 --bind 0.0.0.0 --dir "C:\site" --name "home"
```

## Example image

![ui](/images/ui-v1.1.0.png)

## Usage

```sh
curl -T notes.txt http://127.0.0.1:6200/uploads/notes.txt
curl http://127.0.0.1:6200/uploads/notes.txt
curl -X DELETE http://127.0.0.1:6200/uploads/notes.txt
```

## Limitations

- No authentication or HTTPS. Use it only on networks you trust.
- No POST or server-side scripting. Query strings are ignored.
- Stopping or restarting during a transfer is not yet safe.
