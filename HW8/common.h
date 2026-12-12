#ifndef HW8_COMMON_H
#define HW8_COMMON_H
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define STUDENT "Le Quang Loi - 20235767"
#define MAX_INPUT 4096

static inline int parse_port(const char *text, unsigned short *port) {
    char *end;
    long number;
    const char *p;
    if (!text || !*text) return 0;
    for (p = text; *p; ++p) if (*p < '0' || *p > '9') return 0;
    errno = 0;
    number = strtol(text, &end, 10);
    if (errno || *end || number < 1 || number > 65535) return 0;
    *port = (unsigned short)number;
    return 1;
}
static inline int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}
/* 1: line read; 0: EOF; -1: too long. Empty line is valid input. */
static inline int input_line(char *buffer, size_t capacity) {
    size_t used;
    int ch;
    if (!fgets(buffer, (int)capacity, stdin)) return 0;
    used = strlen(buffer);
    if (used && buffer[used - 1] == '\n') buffer[--used] = '\0';
    else {
        ch = fgetc(stdin);
        if (ch != '\n' && ch != EOF) {
            while ((ch = fgetc(stdin)) != '\n' && ch != EOF) { }
            return -1;
        }
    }
    if (used && buffer[used - 1] == '\r') buffer[--used] = '\0';
    return 1;
}
static inline int wait_fd(int fd, short events) {
    struct pollfd item;
    int ready;
    item.fd = fd; item.events = events; item.revents = 0;
    do { ready = poll(&item, 1, 5000); } while (ready < 0 && errno == EINTR);
    if (ready <= 0) { if (!ready) errno = ETIMEDOUT; return 0; }
    return (item.revents & (events | POLLERR | POLLHUP)) != 0;
}
static inline int send_exact(int fd, const void *data, size_t length) {
    const unsigned char *p = data;
    while (length) {
        ssize_t count = send(fd, p, length, 0);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (!wait_fd(fd, POLLOUT)) return 0;
            continue;
        }
        if (count <= 0) return 0;
        p += (size_t)count; length -= (size_t)count;
    }
    return 1;
}
static inline int receive_exact(int fd, void *data, size_t length) {
    unsigned char *p = data;
    while (length) {
        ssize_t count = recv(fd, p, length, 0);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (!wait_fd(fd, POLLIN)) return 0;
            continue;
        }
        if (count <= 0) return 0;
        p += (size_t)count; length -= (size_t)count;
    }
    return 1;
}
static inline double monotonic_seconds(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
    return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
}
#endif
