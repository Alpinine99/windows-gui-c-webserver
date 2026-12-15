CC := gcc

CC_FLAGS := -Iinclude -DNDEBUG=0
LD_FLAGS := -mwindows -lws2_32

SOURCES := $(wildcard src/*.c)
OBJECTS := $(SOURCES:src/%.c=build/%.o)

all: build/main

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

.PHONY: all run clean

