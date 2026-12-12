#define _POSIX_C_SOURCE 200809L
/* IT4062 HW8 Bai 1 - nonblocking TCP client; readv() for both strings. */
#include "../common.h"
#include <sys/uio.h>

static int receive_strings(int fd, char *digits, size_t dl, char *letters, size_t al) {
    size_t received = 0;
    while (received < dl + al) {
        struct iovec vectors[2];
        size_t skip = received;
        int used = 0;
        ssize_t count;
        if (skip < dl) {
            vectors[used].iov_base = digits + skip; vectors[used++].iov_len = dl - skip;
            skip = 0;
        } else skip -= dl;
        if (skip < al) {
            vectors[used].iov_base = letters + skip; vectors[used++].iov_len = al - skip;
        }
        count = readv(fd, vectors, used);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (!wait_fd(fd, POLLIN)) return 0;
            continue;
        }
        if (count <= 0) return 0;
        received += (size_t)count;
    }
    digits[dl] = '\0'; letters[al] = '\0';
    return 1;
}
int main(int argc, char **argv) {
    unsigned short port;
    struct sockaddr_in address;
    int fd, status = 0, connected;
    char input[MAX_INPUT + 1], digits[MAX_INPUT + 1], letters[MAX_INPUT + 1];
    if (argc != 3 || !parse_port(argv[2], &port)) {
        fprintf(stderr, "Usage: %s IP_Addr Port_Number\n", argv[0]); return 1;
    }
    memset(&address, 0, sizeof(address)); address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (inet_pton(AF_INET, argv[1], &address.sin_addr) != 1) {
        fputs("Invalid server IPv4 address\n", stderr); return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0 || !set_nonblocking(fd)) { perror("socket"); if (fd >= 0) close(fd); return 1; }
    connected = connect(fd, (struct sockaddr *)&address, sizeof(address));
    if (connected < 0) {
        int error;
        socklen_t length = sizeof(error);
        if (errno != EINPROGRESS || !wait_fd(fd, POLLOUT) ||
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) < 0) {
            perror("connect"); close(fd); return 1;
        }
        if (error) { errno = error; perror("connect"); close(fd); return 1; }
    }
    puts(STUDENT " | HW8 Bai 1 nonblocking TCP readv() client");
    puts("Enter letters/digits only; empty line exits (maximum 4096 bytes).");
    for (;;) {
        unsigned char request[2], response[5];
        size_t length, dl, al;
        int read_status;
        printf("Input: "); fflush(stdout);
        read_status = input_line(input, sizeof(input));
        if (read_status == 0 || (read_status > 0 && !*input)) break;
        if (read_status < 0) { puts("Error: Input exceeds 4096 bytes"); continue; }
        length = strlen(input); request[0] = (unsigned char)(length >> 8);
        request[1] = (unsigned char)(length & 255);
        if (!send_exact(fd, request, 2) || !send_exact(fd, input, length) ||
            !receive_exact(fd, response, 5)) {
            puts("Connection failed or timed out"); status = 1; break;
        }
        dl = ((size_t)response[1] << 8) | response[2];
        al = ((size_t)response[3] << 8) | response[4];
        if (response[0] > 1 || dl + al > MAX_INPUT ||
            (response[0] && (dl || al))) {
            puts("Invalid server response"); status = 1; break;
        }
        if (!receive_strings(fd, digits, dl, letters, al)) {
            puts("Connection failed or timed out"); status = 1; break;
        }
        if (response[0]) puts("Error");
        else {
            if (dl) puts(digits);
            if (al) puts(letters);
        }
    }
    close(fd);
    return status;
}
