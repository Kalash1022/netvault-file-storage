CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2

ifeq ($(OS),Windows_NT)
TARGET = resolver.exe
LDLIBS = -lws2_32
else
TARGET = resolver
LDLIBS =
endif

.PHONY: all clean

all: $(TARGET)

$(TARGET): resolver.c
	$(CC) $(CFLAGS) resolver.c -o $(TARGET) $(LDLIBS)

clean:
ifeq ($(OS),Windows_NT)
	cmd /C del /Q $(TARGET) 2>NUL
else
	rm -f $(TARGET)
endif
