CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2
ifeq ($(OS),Windows_NT)
EXE = .exe
LIBS = -lws2_32
else
EXE =
LIBS =
endif
.PHONY: all clean
all: server$(EXE) client$(EXE)
server$(EXE): server.c ../common.h
	$(CC) $(CFLAGS) server.c -o $@ $(LIBS)
client$(EXE): client.c ../common.h
	$(CC) $(CFLAGS) client.c -o $@ $(LIBS)
clean:
ifeq ($(OS),Windows_NT)
	cmd /C del /Q server.exe client.exe 2>NUL
else
	rm -f server client
endif
