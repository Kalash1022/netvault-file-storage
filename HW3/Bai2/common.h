#ifndef COMMON_H
#define COMMON_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <winsock2.h>
typedef SOCKET socket_t;
typedef int socket_length_t;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
typedef int socket_t;
typedef socklen_t socket_length_t;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#endif

static int network_initialize(void)
{
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        fprintf(stderr, "Cannot initialize network library\n");
        return 0;
    }
#endif
    return 1;
}

static void network_cleanup(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

static void socket_close(socket_t socket_fd)
{
#ifdef _WIN32
    closesocket(socket_fd);
#else
    close(socket_fd);
#endif
}

static void print_socket_error(const char *message)
{
#ifdef _WIN32
    fprintf(stderr, "%s (Winsock error %d)\n", message, WSAGetLastError());
#else
    perror(message);
#endif
}

static int parse_port(const char *text, unsigned short *port)
{
    char *end;
    long value;

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || text[0] == '\0' || *end != '\0' ||
        value < 1 || value > 65535)
        return 0;
    *port = (unsigned short)value;
    return 1;
}

#endif
