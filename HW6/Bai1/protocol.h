#ifndef HW6_PROTOCOL_H
#define HW6_PROTOCOL_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <direct.h>
#include <process.h>
typedef SOCKET socket_t;
#define CLOSE_SOCKET closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
typedef int socket_t;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSE_SOCKET close
#endif

#define OP_ENCRYPT 0
#define OP_DECRYPT 1
#define OP_DATA 2
#define OP_ERROR 3
#define CHUNK_SIZE 8192

static inline int network_init(void) {
#ifdef _WIN32
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
    signal(SIGPIPE, SIG_IGN);
    return 1;
#endif
}

static inline void network_done(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

static inline int parse_port(const char *text, unsigned short *port) {
    char *end;
    long value;
    errno = 0;
    value = strtol(text, &end, 10);
    if (errno || !*text || *end || value < 1 || value > 65535)
        return 0;
    *port = (unsigned short)value;
    return 1;
}

static inline int parse_ipv4(const char *text, struct in_addr *result) {
    unsigned int octet[4];
    unsigned char bytes[4];
    char extra;
    int i;
    if (sscanf(text, "%u.%u.%u.%u%c", &octet[0], &octet[1],
               &octet[2], &octet[3], &extra) != 4)
        return 0;
    for (i = 0; i < 4; ++i) {
        if (octet[i] > 255) return 0;
        bytes[i] = (unsigned char)octet[i];
    }
    memcpy(&result->s_addr, bytes, sizeof(bytes));
    return 1;
}

static inline int send_all(socket_t socket_fd, const void *data, size_t length) {
    const unsigned char *p = (const unsigned char *)data;
    int count;
    while (length) {
        count = send(socket_fd, (const char *)p,
                     (int)(length > CHUNK_SIZE ? CHUNK_SIZE : length), 0);
        if (count <= 0) return 0;
        p += count;
        length -= (size_t)count;
    }
    return 1;
}

static inline int receive_all(socket_t socket_fd, void *data, size_t length) {
    unsigned char *p = (unsigned char *)data;
    int count;
    while (length) {
        count = recv(socket_fd, (char *)p,
                     (int)(length > CHUNK_SIZE ? CHUNK_SIZE : length), 0);
        if (count <= 0) return 0;
        p += count;
        length -= (size_t)count;
    }
    return 1;
}

/* The 2-byte Length is network byte order, independent of host endianness. */
static inline int send_packet(socket_t socket_fd, unsigned char opcode,
                              const void *payload, unsigned short length) {
    unsigned char header[3];
    header[0] = opcode;
    header[1] = (unsigned char)(length >> 8);
    header[2] = (unsigned char)(length & 255);
    return send_all(socket_fd, header, sizeof(header)) &&
           send_all(socket_fd, payload, length);
}

static inline int receive_header(socket_t socket_fd, unsigned char *opcode,
                                 unsigned short *length) {
    unsigned char header[3];
    if (!receive_all(socket_fd, header, sizeof(header))) return 0;
    *opcode = header[0];
    *length = (unsigned short)(((unsigned)header[1] << 8) | header[2]);
    return 1;
}

static inline int read_input(char *buffer, size_t capacity) {
    size_t length;
    int ch;
    if (!fgets(buffer, (int)capacity, stdin)) return 0;
    length = strlen(buffer);
    if (length && buffer[length - 1] == '\n') buffer[--length] = '\0';
    else {
        ch = fgetc(stdin);
        if (ch != '\n' && ch != EOF) {
            while ((ch = fgetc(stdin)) != '\n' && ch != EOF) { }
            return -1;
        }
    }
    if (length && buffer[length - 1] == '\r') buffer[length - 1] = '\0';
    return 1;
}

static inline int ensure_directory(const char *name) {
#ifdef _WIN32
    return _mkdir(name) == 0 || errno == EEXIST;
#else
    return mkdir(name, 0755) == 0 || errno == EEXIST;
#endif
}

static inline unsigned char caesar_byte(unsigned char byte,
                                        unsigned int key, int decrypt) {
    unsigned int offset = decrypt ? (26U - key) % 26U : key;
    if (byte >= 'A' && byte <= 'Z')
        return (unsigned char)('A' + (byte - 'A' + offset) % 26U);
    if (byte >= 'a' && byte <= 'z')
        return (unsigned char)('a' + (byte - 'a' + offset) % 26U);
    return byte;
}

#endif
