CC := x86_64-w64-mingw32-gcc

LIBS := -mwindows -lws2_32 -ldwmapi -luxtheme -lshell32
CC_FLAGS := -Wall -Wextra -Iinclude
LD_FLAGS :=  -fuse-ld=lld $(LIBS)

SOURCES := $(wildcard src/*.c)
OBJECTS := $(SOURCES:src/%.c=build/%.o)
TARGET	:= build/winwebs_v1-1-0
RESOURCES := build/resources.res

NDEBUG := 1

all: CC_FLAGS += -DNDEBUG=$(NDEBUG)
all: $(TARGET)

rebuild: clean all

debug: CC_FLAGS += -g -O0
debug: NDEBUG = 0
debug: clean all

$(TARGET): $(OBJECTS)  $(RESOURCES)
	$(CC) -o $@ $^ $(LD_FLAGS)

build/%.o: src/%.c | build
	$(CC) -c -o $@ $< $(CC_FLAGS)

$(RESOURCES): res\resource.rc | build
	windres $< -O coff -o $@

build:
	mkdir $@

run: all
	$(TARGET).exe

clean:
	$(RM) -r build

.PHONY: all run rebuild debug clean
