#define _POSIX_C_SOURCE 200809L
/* IT4062 HW7 Bai 1 - poll()-based TCP Caesar file server. */
#include "protocol.h"

#include <fcntl.h>
#include <poll.h>

#define MAX_CLIENTS 128
#define SERVER_FILE_DIR "server_files"

typedef enum {
    PHASE_RECEIVE = 0,
    PHASE_SEND_DATA,
    PHASE_SEND_ERROR
} ClientPhase;

typedef struct {
    int active;
    int socket_fd;
    unsigned long request_id;
    ClientPhase phase;
    int has_key;
    int decrypt;
    unsigned int key;
    char input_path[256];
    char output_path[256];
    FILE *incoming;
    FILE *outgoing;
    unsigned char header[3];
    size_t header_have;
    unsigned char frame_opcode;
    unsigned short frame_length;
    unsigned char frame_payload[MAX_PAYLOAD];
    size_t payload_have;
    unsigned char send_buffer[CHUNK_SIZE + 3];
    size_t send_length;
    size_t send_offset;
    int send_final;
    int send_is_error;
} ClientSession;

static volatile sig_atomic_t stop_requested = 0;

static void request_stop(int signal_number) {
    (void)signal_number;
    stop_requested = 1;
}

static int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

static int create_temp_file(const char *prefix, char *path, size_t capacity) {
    int fd;
    int length = snprintf(path, capacity, "%s/%sXXXXXX",
                          SERVER_FILE_DIR, prefix);
    if (length < 0 || (size_t)length >= capacity) return -1;
    fd = mkstemp(path);
    return fd;
}

static void close_session_files(ClientSession *client) {
    if (client->incoming) {
        fclose(client->incoming);
        client->incoming = NULL;
    }
    if (client->outgoing) {
        fclose(client->outgoing);
        client->outgoing = NULL;
    }
    if (client->input_path[0]) {
        unlink(client->input_path);
        client->input_path[0] = '\0';
    }
    if (client->output_path[0]) {
        unlink(client->output_path);
        client->output_path[0] = '\0';
    }
}

static void destroy_session(ClientSession *client, int completed) {
    unsigned long request_id = client->request_id;
    close_session_files(client);
    if (client->socket_fd >= 0) close(client->socket_fd);
    if (request_id != 0) {
        printf("Request %lu: %s\n", request_id,
               completed ? "completed" : "failed or disconnected");
        fflush(stdout);
    }
    memset(client, 0, sizeof(*client));
    client->socket_fd = -1;
}

static void schedule_error(ClientSession *client) {
    close_session_files(client);
    client->phase = PHASE_SEND_ERROR;
    client->send_buffer[0] = OP_ERROR;
    client->send_buffer[1] = 0;
    client->send_buffer[2] = 0;
    client->send_length = 3;
    client->send_offset = 0;
    client->send_final = 1;
    client->send_is_error = 1;
}

static unsigned char shifted_byte(unsigned char value,
                                  unsigned int key, int decrypt) {
    return caesar_byte(value, key, decrypt);
}

static int transform_file(const char *source_path, const char *target_path,
                          unsigned int key, int decrypt) {
    FILE *source = fopen(source_path, "rb");
    FILE *target = NULL;
    unsigned char buffer[CHUNK_SIZE];
    size_t count, i;
    int success = 1;

    if (!source) return 0;
    target = fopen(target_path, "wb");
    if (!target) {
        fclose(source);
        return 0;
    }
    while ((count = fread(buffer, 1, sizeof(buffer), source)) > 0) {
        for (i = 0; i < count; ++i)
            buffer[i] = shifted_byte(buffer[i], key, decrypt);
        if (fwrite(buffer, 1, count, target) != count) {
            success = 0;
            break;
        }
    }
    if (ferror(source)) success = 0;
    if (fclose(source) != 0) success = 0;
    if (fclose(target) != 0) success = 0;
    return success;
}

static int prepare_next_data_packet(ClientSession *client) {
    size_t count = fread(client->send_buffer + 3, 1, CHUNK_SIZE,
                         client->outgoing);
    if (ferror(client->outgoing)) return 0;
    client->send_buffer[0] = OP_DATA;
    client->send_buffer[1] = (unsigned char)(count >> 8);
    client->send_buffer[2] = (unsigned char)(count & 0xff);
    client->send_length = count + 3;
    client->send_offset = 0;
    client->send_final = count == 0;
    return 1;
}

static int begin_response(ClientSession *client) {
    int output_fd;
    FILE *output_file;

    if (!client->incoming) return 0;
    if (fclose(client->incoming) != 0) {
        client->incoming = NULL;
        return 0;
    }
    client->incoming = NULL;

    output_fd = create_temp_file("hw7_out_", client->output_path,
                                 sizeof(client->output_path));
    if (output_fd < 0) return 0;
    output_file = fdopen(output_fd, "wb");
    if (!output_file) {
        close(output_fd);
        return 0;
    }
    if (fclose(output_file) != 0) return 0;

    if (!transform_file(client->input_path, client->output_path,
                        client->key, client->decrypt))
        return 0;
    client->outgoing = fopen(client->output_path, "rb");
    if (!client->outgoing) return 0;

    client->phase = PHASE_SEND_DATA;
    return prepare_next_data_packet(client);
}

static int process_frame(ClientSession *client) {
    if (!client->has_key) {
        unsigned int key = 0;
        size_t i;
        if ((client->frame_opcode != OP_ENCRYPT &&
             client->frame_opcode != OP_DECRYPT) ||
            client->frame_length == 0 || client->frame_length > 2)
            return 0;
        for (i = 0; i < client->frame_length; ++i) {
            unsigned char ch = client->frame_payload[i];
            if (ch < '0' || ch > '9') return 0;
            key = key * 10U + (unsigned int)(ch - '0');
        }
        if (key > 25) return 0;
        client->key = key;
        client->decrypt = client->frame_opcode == OP_DECRYPT;
        client->has_key = 1;
        return 1;
    }

    if (client->frame_opcode != OP_DATA)
        return 0;
    if (client->frame_length == 0)
        return begin_response(client);
    return fwrite(client->frame_payload, 1, client->frame_length,
                  client->incoming) == client->frame_length;
}

static int valid_header(const ClientSession *client) {
    if (!client->has_key) {
        return (client->frame_opcode == OP_ENCRYPT ||
                client->frame_opcode == OP_DECRYPT) &&
               client->frame_length >= 1 && client->frame_length <= 2;
    }
    return client->frame_opcode == OP_DATA;
}

/* Consume complete or partial frames without blocking the poll() loop. */
static int read_client_data(ClientSession *client) {
    while (client->phase == PHASE_RECEIVE) {
        if (client->header_have < sizeof(client->header)) {
            ssize_t count = recv(client->socket_fd,
                                 client->header + client->header_have,
                                 sizeof(client->header) - client->header_have,
                                 0);
            if (count < 0 && errno == EINTR) continue;
            if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                return 1;
            if (count <= 0) return 0;
            client->header_have += (size_t)count;
            if (client->header_have < sizeof(client->header)) continue;

            client->frame_opcode = client->header[0];
            client->frame_length = (unsigned short)(
                ((unsigned int)client->header[1] << 8) |
                (unsigned int)client->header[2]);
            client->payload_have = 0;
            if (!valid_header(client)) {
                schedule_error(client);
                return 1;
            }
            if (client->frame_length == 0) {
                if (!process_frame(client)) {
                    schedule_error(client);
                    return 1;
                }
                client->header_have = 0;
                if (client->phase != PHASE_RECEIVE) return 1;
                continue;
            }
        }

        if (client->payload_have < client->frame_length) {
            ssize_t count = recv(client->socket_fd,
                                 client->frame_payload + client->payload_have,
                                 client->frame_length - client->payload_have,
                                 0);
            if (count < 0 && errno == EINTR) continue;
            if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                return 1;
            if (count <= 0) return 0;
            client->payload_have += (size_t)count;
            if (client->payload_have < client->frame_length) continue;
        }

        if (!process_frame(client)) {
            schedule_error(client);
            return 1;
        }
        client->header_have = 0;
        client->payload_have = 0;
        if (client->phase != PHASE_RECEIVE) return 1;
    }
    return 1;
}

static int write_client_data(ClientSession *client) {
    while (client->send_offset < client->send_length) {
        ssize_t count = send(client->socket_fd,
                             client->send_buffer + client->send_offset,
                             client->send_length - client->send_offset, 0);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return 1;
        if (count <= 0) return 0;
        client->send_offset += (size_t)count;
    }

    if (client->send_is_error || client->send_final) {
        destroy_session(client, !client->send_is_error);
        return 1;
    }
    if (!prepare_next_data_packet(client))
        schedule_error(client);
    return 1;
}

static void accept_clients(int listener, ClientSession clients[],
                           unsigned long *next_request_id) {
    for (;;) {
        int peer = accept(listener, NULL, NULL);
        int slot;
        int input_fd;
        if (peer < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) return;
            perror("accept");
            return;
        }
        if (!set_nonblocking(peer)) {
            close(peer);
            continue;
        }
        for (slot = 0; slot < MAX_CLIENTS; ++slot)
            if (!clients[slot].active) break;
        if (slot == MAX_CLIENTS) {
            close(peer);
            continue;
        }

        memset(&clients[slot], 0, sizeof(clients[slot]));
        clients[slot].active = 1;
        clients[slot].socket_fd = peer;
        clients[slot].phase = PHASE_RECEIVE;
        clients[slot].request_id = ++(*next_request_id);

        input_fd = create_temp_file("hw7_in_", clients[slot].input_path,
                                    sizeof(clients[slot].input_path));
        if (input_fd < 0) {
            schedule_error(&clients[slot]);
            continue;
        }
        clients[slot].incoming = fdopen(input_fd, "wb");
        if (!clients[slot].incoming) {
            close(input_fd);
            schedule_error(&clients[slot]);
        }
    }
}

int main(int argc, char **argv) {
    unsigned short port;
    int listener, reuse = 1;
    struct sockaddr_in address;
    static ClientSession clients[MAX_CLIENTS];
    unsigned long next_request_id = 0;
    struct sigaction action;
    size_t i;

    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]);
        return 1;
    }
    if (!ensure_directory(SERVER_FILE_DIR)) {
        fprintf(stderr, "Cannot create directory: %s\n", SERVER_FILE_DIR);
        return 1;
    }

    memset(clients, 0, sizeof(clients));
    for (i = 0; i < MAX_CLIENTS; ++i) clients[i].socket_fd = -1;
    memset(&action, 0, sizeof(action));
    action.sa_handler = request_stop;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    signal(SIGPIPE, SIG_IGN);

    listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        perror("socket");
        return 1;
    }
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(listener, MAX_CLIENTS) < 0 || !set_nonblocking(listener)) {
        perror("bind/listen");
        close(listener);
        return 1;
    }

    printf("Le Quang Loi - 20235767 | HW7 Bai 1 poll() server | port %u\n",
           (unsigned int)port);
    fflush(stdout);

    while (!stop_requested) {
        struct pollfd descriptors[MAX_CLIENTS + 1];
        int slots[MAX_CLIENTS + 1];
        nfds_t count = 1;
        int result;

        descriptors[0].fd = listener;
        descriptors[0].events = POLLIN;
        descriptors[0].revents = 0;
        slots[0] = -1;
        for (i = 0; i < MAX_CLIENTS; ++i) {
            if (!clients[i].active) continue;
            descriptors[count].fd = clients[i].socket_fd;
            descriptors[count].events =
                clients[i].phase == PHASE_RECEIVE ? POLLIN : POLLOUT;
            descriptors[count].revents = 0;
            slots[count] = (int)i;
            ++count;
        }

        result = poll(descriptors, count, 1000);
        if (result < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }
        if (descriptors[0].revents & POLLIN)
            accept_clients(listener, clients, &next_request_id);

        for (nfds_t item = 1; item < count; ++item) {
            short events = descriptors[item].revents;
            int slot = slots[item];
            ClientSession *client;
            if (!events || slot < 0) continue;
            client = &clients[slot];
            if (!client->active) continue;
            if (events & POLLNVAL) {
                destroy_session(client, 0);
                continue;
            }
            if (client->phase == PHASE_RECEIVE &&
                (events & (POLLIN | POLLHUP | POLLERR))) {
                if (!read_client_data(client)) {
                    destroy_session(client, 0);
                    continue;
                }
            }
            if (!client->active) continue;
            if (client->phase != PHASE_RECEIVE &&
                (events & (POLLOUT | POLLHUP | POLLERR))) {
                if (!write_client_data(client) && client->active)
                    destroy_session(client, 0);
            }
        }
    }

    for (i = 0; i < MAX_CLIENTS; ++i)
        if (clients[i].active) destroy_session(&clients[i], 0);
    close(listener);
    return 0;
}