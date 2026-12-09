CC = gcc
CPPFLAGS = -D_GNU_SOURCE -Isrc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread
LDLIBS = -lcrypto -lsqlite3 -pthread
SOURCES = src/server.c src/protocol.c src/storage.c

.PHONY: all clean test
all: bin/server-simple
bin/server-simple: $(SOURCES) src/protocol.h src/storage.h
	mkdir -p bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) -o $@ $(LDFLAGS) $(LDLIBS)
test: all
	python3 tests/integration.py --server bin/server-simple
clean:
	rm -f bin/server-simple
