CC = gcc
CPPFLAGS = -D_GNU_SOURCE -Isrc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread
LDLIBS = -lssl -lcrypto -lsqlite3 -pthread
SOURCES = src/server.c src/protocol.c src/storage.c

.PHONY: all clean test
all: bin/server
bin/server: $(SOURCES) src/protocol.h src/storage.h
	mkdir -p bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) -o $@ $(LDFLAGS) $(LDLIBS)
test: all
	python3 tests/integration.py --server bin/server
clean:
	rm -f bin/server
