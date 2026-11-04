CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2

ifeq ($(OS),Windows_NT)
EXE = .exe
LDLIBS = -lws2_32
else
EXE =
LDLIBS =
endif

.PHONY: all clean
all: server$(EXE) client$(EXE)

server$(EXE): server.c common.h
	$(CC) $(CFLAGS) server.c -o $@ $(LDLIBS)

client$(EXE): client.c common.h
	$(CC) $(CFLAGS) client.c -o $@ $(LDLIBS)

clean:

ifeq ($(OS),Windows_NT)
	cmd /C del /Q server.exe client.exe 2>NUL
else
	rm -f server server.exe client client.exe
endif
