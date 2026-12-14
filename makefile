CC := gcc

CC_FLAGS := -Iinclude -DNDEBUG=0
LD_FLAGS := -mwindows

all: build/main

build/main: build/window.o build/app.o
	$(CC) -o $@ $^ $(LD_FLAGS)

build/%.o: src/%.c | build
	$(CC) -c -o $@ $< $(CC_FLAGS)

build:
	mkdir $@

run: all
	.\build\main.exe

clean:
	$(RM) -r build

.PHONY: all run clean

