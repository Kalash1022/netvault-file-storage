CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2
.PHONY: all clean
ifeq ($(OS),Windows_NT)
all: server.exe client.exe
server.exe: server_windows_demo.c common.h
	$(CC) $(CFLAGS) server_windows_demo.c -o server.exe -lws2_32
client.exe: client.c common.h
	$(CC) $(CFLAGS) client.c -o client.exe -lws2_32
clean:
	cmd /C del /Q server.exe client.exe 2>NUL
else
all: server client
server: server.c common.h
	$(CC) $(CFLAGS) server.c -o server
client: client.c common.h
	$(CC) $(CFLAGS) client.c -o client
clean:
	rm -f server client
endif
