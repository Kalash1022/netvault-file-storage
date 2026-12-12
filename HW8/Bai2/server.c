#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
/* IT4062 HW8 Bai 2 - UDP DNS, O_ASYNC + F_SETOWN + SIGIO. */
#include "signal_io.h"
#include "resolver.h"

int main(int argc, char **argv) {
    unsigned short port;
    int fd, status = 0;
    struct sockaddr_in address;
    SignalIO state;
    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]); return 1;
    }
    fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { perror("socket"); return 1; }
    memset(&address, 0, sizeof(address)); address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY); address.sin_port = htons(port);
    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        !enable_signal_io(fd, &state)) {
        perror("bind/signal-driven I/O"); close(fd); return 1;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf(STUDENT " | HW8 Bai 2 UDP SIGIO server | port %u\n", (unsigned)port);
    puts("F_SETOWN + O_NONBLOCK + O_ASYNC enabled; SIGIO wakes the receive loop.");
    while (!io_stopping) {
        if (io_notification) { puts("SIGIO received"); io_notification = 0; }
        for (;;) {
            char query[QUERY_LIMIT + 2], response[RESPONSE_LIMIT];
            struct sockaddr_in peer;
            socklen_t length = sizeof(peer);
            ssize_t count = recvfrom(fd, query, sizeof(query), 0,
                                     (struct sockaddr *)&peer, &length);
            ssize_t sent;
            if (count < 0 && errno == EINTR) { if (io_stopping) break; continue; }
            if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
            if (count < 0) { perror("recvfrom"); status = 1; io_stopping = 1; break; }
            if (count == 0 || count > QUERY_LIMIT || memchr(query, '\0', (size_t)count)) {
                strcpy(response, "Not found information");
            } else {
                query[count] = '\0';
                resolve_query(query, response, sizeof(response));
            }
            do {
                sent = sendto(fd, response, strlen(response), 0,
                              (struct sockaddr *)&peer, length);
            } while (sent < 0 && errno == EINTR && !io_stopping);
            if (sent < 0) perror("sendto");
            printf("Query bytes=%ld -> %s\n", (long)count, response);
            if (io_stopping) break;
        }
        if (!io_stopping && wait_for_sigio(&state, NULL) < 0 && !io_stopping) {
            perror("wait for SIGIO"); status = 1; break;
        }
    }
    finish_signal_io(fd, &state);
    return status;
}
