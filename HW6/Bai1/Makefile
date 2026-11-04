CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2
ifeq ($(OS),Windows_NT)
EXE = .exe
THREAD_LIBS = -lws2_32
else
EXE =
THREAD_LIBS = -pthread
endif
.PHONY: all clean
all: server$(EXE) client$(EXE)
server$(EXE): server.c protocol.h
	$(CC) $(CFLAGS) server.c -o $@ $(THREAD_LIBS)
client$(EXE): client.c protocol.h
	$(CC) $(CFLAGS) client.c -o $@ $(THREAD_LIBS)
clean:
ifeq ($(OS),Windows_NT)
	cmd /C del /Q server.exe client.exe 2>NUL
else
	rm -f server client
endif
