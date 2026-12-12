CC = gcc
CPPFLAGS = -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O2

.PHONY: all clean
all: server client
server: server.c common.h
	$(CC) $(CPPFLAGS) $(CFLAGS) server.c -o server
client: client.c common.h
	$(CC) $(CPPFLAGS) $(CFLAGS) client.c -o client
clean:
	rm -f server client
