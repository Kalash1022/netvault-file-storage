#define _POSIX_C_SOURCE 200809L
/* IT4062 HW8 Bai 1 - nonblocking TCP + writev(). */
#include "../common.h"
#include <sys/uio.h>

#define MAX_CLIENTS 64
typedef struct {
    int fd;
    unsigned char request_header[2];
    size_t header_have, input_have, input_length;
    unsigned char input[MAX_INPUT];
    unsigned char reply_header[5];
    char digits[MAX_INPUT], letters[MAX_INPUT];
    size_t digit_length, letter_length, sent;
    int sending, closing;
} Client;

static Client clients[MAX_CLIENTS];
static volatile sig_atomic_t stopping;
static void stop_server(int signo) { (void)signo; stopping = 1; }
static void close_client(Client *client) {
    if (client->fd >= 0) close(client->fd);
    memset(client, 0, sizeof(*client));
    client->fd = -1;
}
static void prepare_reply(Client *client, int invalid) {
    size_t i;
    client->digit_length = client->letter_length = 0;
    for (i = 0; !invalid && i < client->input_length; ++i) {
        unsigned char c = client->input[i];
        if (c >= '0' && c <= '9') client->digits[client->digit_length++] = (char)c;
        else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
            client->letters[client->letter_length++] = (char)c;
        else invalid = 1;
    }
    if (invalid) client->digit_length = client->letter_length = 0;
    client->reply_header[0] = (unsigned char)invalid;
    client->reply_header[1] = (unsigned char)(client->digit_length >> 8);
    client->reply_header[2] = (unsigned char)(client->digit_length & 255);
    client->reply_header[3] = (unsigned char)(client->letter_length >> 8);
    client->reply_header[4] = (unsigned char)(client->letter_length & 255);
    client->sent = 0;
    client->sending = 1;
}
/* Receive only the current frame. Leave pipelined frames in the socket. */
static int read_request(Client *client) {
    for (;;) {
        unsigned char *target;
        size_t needed;
        ssize_t count;
        if (client->header_have < 2) {
            target = client->request_header + client->header_have;
            needed = 2 - client->header_have;
        } else {
            target = client->input + client->input_have;
            needed = client->input_length - client->input_have;
        }
        count = recv(client->fd, target, needed, 0);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return 1;
        if (count <= 0) return 0;
        if (client->header_have < 2) {
            client->header_have += (size_t)count;
            if (client->header_have == 2) {
                client->input_length = ((size_t)client->request_header[0] << 8) |
                                      client->request_header[1];
                if (client->input_length == 0) return 0;
                if (client->input_length > MAX_INPUT) {
                    client->closing = 1; prepare_reply(client, 1); return 1;
                }
            }
        } else {
            client->input_have += (size_t)count;
            if (client->input_have == client->input_length) {
                prepare_reply(client, 0); return 1;
            }
        }
    }
}
/* Rebuild iovecs after every partial write: TCP may accept only a prefix. */
static int write_reply(Client *client) {
    struct iovec vectors[3];
    unsigned char *bases[3];
    size_t lengths[3], skip = client->sent;
    int i, vector_count = 0;
    ssize_t count;
    bases[0] = client->reply_header;
    bases[1] = (unsigned char *)client->digits;
    bases[2] = (unsigned char *)client->letters;
    lengths[0] = 5; lengths[1] = client->digit_length; lengths[2] = client->letter_length;
    for (i = 0; i < 3; ++i) {
        if (skip >= lengths[i]) { skip -= lengths[i]; continue; }
        vectors[vector_count].iov_base = bases[i] + skip;
        vectors[vector_count++].iov_len = lengths[i] - skip;
        skip = 0;
    }
    count = writev(client->fd, vectors, vector_count);
    if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) return 1;
    if (count <= 0) return 0;
    client->sent += (size_t)count;
    if (client->sent == 5 + client->digit_length + client->letter_length) {
        printf("writev fd=%d: %s; digits=%lu, letters=%lu\n", client->fd,
               client->reply_header[0] ? "Error" : "OK",
               (unsigned long)client->digit_length, (unsigned long)client->letter_length);
        if (client->closing) return 0;
        client->sending = 0; client->header_have = client->input_have = 0;
    }
    return 1;
}
int main(int argc, char **argv) {
    unsigned short port;
    struct sockaddr_in address;
    struct sigaction action;
    int listener, reuse = 1, i, status = 0;
    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]); return 1;
    }
    for (i = 0; i < MAX_CLIENTS; ++i) clients[i].fd = -1;
    signal(SIGPIPE, SIG_IGN);
    memset(&action, 0, sizeof(action)); action.sa_handler = stop_server;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL); sigaction(SIGTERM, &action, NULL);
    listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) { perror("socket"); return 1; }
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    memset(&address, 0, sizeof(address)); address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY); address.sin_port = htons(port);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(listener, MAX_CLIENTS) < 0 || !set_nonblocking(listener)) {
        perror("bind/listen"); close(listener); return 1;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf(STUDENT " | HW8 Bai 1 nonblocking TCP writev() server | port %u\n", (unsigned)port);
    while (!stopping) {
        struct pollfd fds[MAX_CLIENTS + 1];
        int slots[MAX_CLIENTS + 1], ready;
        nfds_t used = 1, item;
        fds[0].fd = listener; fds[0].events = POLLIN; fds[0].revents = 0;
        for (i = 0; i < MAX_CLIENTS; ++i) {
            if (clients[i].fd < 0) continue;
            fds[used].fd = clients[i].fd;
            fds[used].events = clients[i].sending ? POLLOUT : POLLIN;
            fds[used].revents = 0; slots[used++] = i;
        }
        ready = poll(fds, used, 1000);
        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("poll"); status = 1; break;
        }
        for (item = 1; item < used; ++item) {
            Client *client = &clients[slots[item]];
            short events = fds[item].revents;
            if (!events) continue;
            if (events & POLLNVAL) { close_client(client); continue; }
            if (client->sending) {
                if ((events & (POLLOUT | POLLHUP | POLLERR)) && !write_reply(client))
                    close_client(client);
            } else if ((events & (POLLIN | POLLHUP | POLLERR)) && !read_request(client))
                close_client(client);
        }
        if (fds[0].revents & POLLIN) {
            int accepted;
            for (accepted = 0; accepted < MAX_CLIENTS; ++accepted) {
                int peer = accept(listener, NULL, NULL), slot;
                if (peer < 0) {
                    if (errno == EINTR) continue;
                    break;
                }
                if (!set_nonblocking(peer)) { close(peer); continue; }
                for (slot = 0; slot < MAX_CLIENTS; ++slot) if (clients[slot].fd < 0) break;
                if (slot == MAX_CLIENTS) { close(peer); continue; }
                clients[slot].fd = peer;
            }
        }
    }
    close(listener);
    for (i = 0; i < MAX_CLIENTS; ++i) close_client(&clients[i]);
    return status;
}
