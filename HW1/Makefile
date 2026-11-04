CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2

ifeq ($(OS),Windows_NT)
TARGET = account_manager.exe
else
TARGET = account_manager
endif

.PHONY: all clean
all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) main.c -o $(TARGET)

clean:
ifeq ($(OS),Windows_NT)
	cmd /C del /Q $(TARGET)
else
	rm -f $(TARGET)
endif
