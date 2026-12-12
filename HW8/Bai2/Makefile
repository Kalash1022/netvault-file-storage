CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O2

.PHONY: all clean
all: server client
server: server.c ../common.h signal_io.h resolver.h
	$(CC) $(CFLAGS) server.c -o server
client: client.c ../common.h signal_io.h resolver.h
	$(CC) $(CFLAGS) client.c -o client
clean:
	rm -f server client
