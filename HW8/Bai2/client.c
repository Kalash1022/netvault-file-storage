#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
/* IT4062 HW8 Bai 2 - connected UDP client with signal-driven receive. */
#include "signal_io.h"
#include "resolver.h"

int main(int argc, char **argv) {
    unsigned short port;
    struct sockaddr_in address;
    SignalIO state;
    int fd, status = 0;
    char query[QUERY_LIMIT + 1], response[RESPONSE_LIMIT];
    if (argc != 3 || !parse_port(argv[2], &port)) {
        fprintf(stderr, "Usage: %s IP_Addr Port_Number\n", argv[0]); return 1;
    }
    memset(&address, 0, sizeof(address)); address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (inet_pton(AF_INET, argv[1], &address.sin_addr) != 1) {
        fputs("Invalid server IPv4 address\n", stderr); return 1;
    }
    fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { perror("socket"); return 1; }
    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        !enable_signal_io(fd, &state)) {
        perror("connect/signal-driven I/O"); close(fd); return 1;
    }
    puts(STUDENT " | HW8 Bai 2 UDP SIGIO client");
    puts("Enter domain/IPv4; empty line exits. DNS results depend on the current network.");
    while (!io_stopping) {
        int read_status;
        ssize_t count;
        double deadline;
        printf("Input: "); fflush(stdout);
        read_status = input_line(query, sizeof(query));
        if (!read_status || (read_status > 0 && !*query)) break;
        if (read_status < 0) { puts("Error: Query exceeds 253 bytes"); continue; }
        do { count = send(fd, query, strlen(query), 0); } while (count < 0 && errno == EINTR);
        if (count != (ssize_t)strlen(query)) { perror("send"); status = 1; break; }
        deadline = monotonic_seconds() + 10.0;
        for (;;) {
            struct timespec timeout;
            double remaining;
            count = recv(fd, response, sizeof(response) - 1, 0);
            if (count >= 0) {
                response[count] = '\0'; puts(response); break;
            }
            if (errno == EINTR) { if (io_stopping) break; continue; }
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                perror("recv"); status = 1; break;
            }
            remaining = deadline - monotonic_seconds();
            if (remaining <= 0) { puts("Response timed out after 10 seconds"); status = 1; break; }
            timeout.tv_sec = (time_t)remaining;
            timeout.tv_nsec = (long)((remaining - timeout.tv_sec) * 1000000000.0);
            if (wait_for_sigio(&state, &timeout) < 0) {
                if (!io_stopping) perror("wait for SIGIO");
                status = io_stopping ? 0 : 1; break;
            }
        }
        if (status) break;
    }
    finish_signal_io(fd, &state);
    return status;
}
