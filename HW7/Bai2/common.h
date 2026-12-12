#ifndef HW7_BAI2_COMMON_H
#define HW7_BAI2_COMMON_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
typedef SOCKET socket_t;
#define CLOSE_SOCKET closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int socket_t;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSE_SOCKET close
#endif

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

static inline int send_all(socket_t socket_fd, const char *buffer, size_t length) {
    int sent;
    while (length) {
        sent = send(socket_fd, buffer, (int)length, 0);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return 0;
        buffer += sent;
        length -= (size_t)sent;
    }
    return 1;
}

static inline int send_line(socket_t socket_fd, const char *line) {
    return send_all(socket_fd, line, strlen(line)) &&
           send_all(socket_fd, "\n", 1);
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
    if (length && buffer[length - 1] == '\r')
        buffer[length - 1] = '\0';
    return 1;
}

#endif
