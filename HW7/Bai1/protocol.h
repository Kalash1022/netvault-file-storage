#ifndef HW7_BAI1_PROTOCOL_H
#define HW7_BAI1_PROTOCOL_H

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#define OP_ENCRYPT 0
#define OP_DECRYPT 1
#define OP_DATA 2
#define OP_ERROR 3
#define CHUNK_SIZE 8192
#define MAX_PAYLOAD 65535

static inline int send_all(int fd, const void *data, size_t length) {
    const unsigned char *cursor = (const unsigned char *)data;
    while (length > 0) {
        ssize_t sent = send(fd, cursor, length, 0);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return 0;
        cursor += (size_t)sent;
        length -= (size_t)sent;
    }
    return 1;
}

static inline int receive_all(int fd, void *data, size_t length) {
    unsigned char *cursor = (unsigned char *)data;
    while (length > 0) {
        ssize_t received = recv(fd, cursor, length, 0);
        if (received < 0 && errno == EINTR) continue;
        if (received <= 0) return 0;
        cursor += (size_t)received;
        length -= (size_t)received;
    }
    return 1;
}

static inline int send_packet(int fd, unsigned char opcode,
                       const void *payload, unsigned short length) {
    unsigned char header[3];
    header[0] = opcode;
    header[1] = (unsigned char)(length >> 8);
    header[2] = (unsigned char)(length & 0xff);
    return send_all(fd, header, sizeof(header)) &&
           (length == 0 || send_all(fd, payload, length));
}

static inline int receive_header(int fd, unsigned char *opcode,
                          unsigned short *length) {
    unsigned char header[3];
    if (!receive_all(fd, header, sizeof(header))) return 0;
    *opcode = header[0];
    *length = (unsigned short)(((unsigned int)header[1] << 8) | header[2]);
    return 1;
}

static inline int read_input(char *buffer, size_t capacity) {
    size_t length;
    int ch;
    if (!fgets(buffer, (int)capacity, stdin)) return 0;
    length = strlen(buffer);
    if (length && buffer[length - 1] == '\n') {
        buffer[--length] = '\0';
    } else {
        ch = fgetc(stdin);
        if (ch != '\n' && ch != EOF) {
            while ((ch = fgetc(stdin)) != '\n' && ch != EOF) { }
            return -1;
        }
    }
    if (length && buffer[length - 1] == '\r') buffer[length - 1] = '\0';
    return 1;
}

static inline int parse_port(const char *text, unsigned short *port) {
    char *end;
    long value;
    errno = 0;
    value = strtol(text, &end, 10);
    if (errno || !*text || *end || value < 1 || value > 65535) return 0;
    *port = (unsigned short)value;
    return 1;
}

static inline unsigned char caesar_byte(unsigned char value,
                                 unsigned int key, int decrypt) {
    unsigned int shift = decrypt ? (26U - key) % 26U : key;
    if (value >= 'A' && value <= 'Z')
        return (unsigned char)('A' + (value - 'A' + shift) % 26U);
    if (value >= 'a' && value <= 'z')
        return (unsigned char)('a' + (value - 'a' + shift) % 26U);
    return value;
}

static inline int ensure_directory(const char *path) {
    struct stat info;
    if (mkdir(path, 0755) == 0 || errno == EEXIST) {
        return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
    }
    return 0;
}

#endif