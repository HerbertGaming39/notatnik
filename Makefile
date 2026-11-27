CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Isrc
CFLAGS += -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700

# Repository the update check asks for its newest release.
REPO ?= HerbertGaming39/notatnik
CFLAGS += -DNOTATNIK_REPO=\"$(REPO)\"
LDFLAGS ?=

SOURCES := $(wildcard src/*.c)
OBJECTS := $(SOURCES:.c=.o)
TARGET := notatnik
STATIC_TARGET := build/notatnik-static

.PHONY: all clean run iso static

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $@ $(LDFLAGS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

# Statically linked build used inside the live ISO, where there is no glibc.
static: $(STATIC_TARGET)

$(STATIC_TARGET): $(SOURCES) $(wildcard src/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) -static $(SOURCES) -o $@

# Bootable live ISO (needs python3 with pycdlib: pip install pycdlib)
iso: $(TARGET)
	sh tools/build-iso.sh

clean:
	rm -f $(OBJECTS) $(TARGET)
