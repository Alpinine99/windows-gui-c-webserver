CC := x86_64-w64-mingw32-gcc

CC_FLAGS := -Wall -Wextra -Wno-unused-parameter -Iinclude -DNDEBUG=1
LD_FLAGS := -mwindows -lws2_32

SOURCES := $(wildcard src/*.c)
OBJECTS := $(SOURCES:src/%.c=build/%.o)

all: build/main

rebuild: clean all

debug: CC_FLAGS += -g -O0
debug: clean all

build/main: $(OBJECTS)
	$(CC) -o $@ $^ $(LD_FLAGS)

build/%.o: src/%.c | build
	$(CC) -c -o $@ $< $(CC_FLAGS)

build:
	mkdir $@

run: all
	.\build\main.exe

clean:
	$(RM) -r build

.PHONY: all run rebuild debug clean
