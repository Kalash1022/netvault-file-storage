#define _POSIX_C_SOURCE 200809L
/* IT4062 HW7 Bai 2 - Le Quang Loi 20235767: TCP authentication with select(). */
#include "common.h"
#include <fcntl.h>
#include <sys/stat.h>

#define MAX_ACCOUNTS 256
#define MAX_CLIENTS 64
#define FIELD_SIZE 63
#define LINE_SIZE 255
#define OUT_SIZE 8192
#define ACCOUNT_FILE "account.txt"

typedef struct {
    char username[FIELD_SIZE + 1];
    char password[FIELD_SIZE + 1];
    int active;
    unsigned int failures;
} Account;

typedef struct {
    int fd;
    int account_index;
    char line[LINE_SIZE + 1];
    size_t used;
    int discarding;
    char output[OUT_SIZE];
    size_t output_used;
    size_t output_sent;
    int closing;
} Client;

static Account accounts[MAX_ACCOUNTS];
static size_t account_count;
static Client clients[MAX_CLIENTS];
static volatile sig_atomic_t stopping;

static void stop_server(int signo) { (void)signo; stopping = 1; }

static int nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

static int load_accounts(void) {
    FILE *file = fopen(ACCOUNT_FILE, "r");
    char line[256], user[64], password[64], status[2], extra[2];
    int fields, success = 1;
    if (!file) { perror(ACCOUNT_FILE); return 0; }
    while (fgets(line, sizeof(line), file)) {
        size_t i;
        if (!strchr(line, '\n') && !feof(file)) { success = 0; break; }
        fields = sscanf(line, "%63s %63s %1s %1s", user, password, status, extra);
        if (fields == EOF) continue;
        if (fields != 3 || (status[0] != '0' && status[0] != '1') ||
            account_count == MAX_ACCOUNTS) { success = 0; break; }
        for (i = 0; i < account_count; ++i)
            if (strcmp(accounts[i].username, user) == 0) break;
        if (i < account_count) { success = 0; break; }
        strcpy(accounts[account_count].username, user);
        strcpy(accounts[account_count].password, password);
        accounts[account_count].active = status[0] - '0';
        accounts[account_count].failures = 0;
        ++account_count;
    }
    if (ferror(file)) success = 0;
    if (fclose(file) != 0) success = 0;
    if (!success || account_count == 0) {
        fputs("Invalid/empty account.txt (unique user, password, status 0 or 1 required)\n", stderr);
        return 0;
    }
    return 1;
}

/* Save a completed new file before atomically replacing account.txt. */
static int save_accounts(void) {
    char path[] = "account.txt.XXXXXX";
    int fd = mkstemp(path), success = 1;
    FILE *file;
    size_t i;
    if (fd < 0) return 0;
    file = fdopen(fd, "w");
    if (!file) { close(fd); unlink(path); return 0; }
    for (i = 0; i < account_count; ++i) {
        if (fprintf(file, "%s %s %d\n", accounts[i].username,
                    accounts[i].password, accounts[i].active) < 0) {
            success = 0;
            break;
        }
    }
    if (fflush(file) != 0) success = 0;
    if (success && fsync(fd) != 0) success = 0;
    if (fclose(file) != 0) success = 0;
    if (success && rename(path, ACCOUNT_FILE) == 0) return 1;
    unlink(path);
    return 0;
}

static void close_client(Client *client) {
    if (client->fd >= 0) close(client->fd);
    memset(client, 0, sizeof(*client));
    client->fd = -1;
    client->account_index = -1;
}

/* Queue replies; a slow client must never block the select() event loop. */
static int reply(Client *client, const char *line) {
    size_t length = strlen(line);
    if (client->output_sent) {
        memmove(client->output, client->output + client->output_sent,
                client->output_used - client->output_sent);
        client->output_used -= client->output_sent;
        client->output_sent = 0;
    }
    if (length + 1 > OUT_SIZE - client->output_used) return 0;
    memcpy(client->output + client->output_used, line, length);
    client->output_used += length;
    client->output[client->output_used++] = '\n';
    return 1;
}

static int flush_reply(Client *client) {
    ssize_t count = send(client->fd, client->output + client->output_sent,
                         client->output_used - client->output_sent, 0);
    if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
        return 1;
    if (count <= 0) return 0;
    client->output_sent += (size_t)count;
    if (client->output_sent == client->output_used) {
        client->output_sent = client->output_used = 0;
        if (client->closing) return 0;
    }
    return 1;
}

static int handle_request(Client *client, const char *line) {
    char user[64], password[64], extra[2], response[128];
    size_t index;
    Account *account;
    int fields;
    if (strcmp(line, "LOGOUT") == 0) {
        if (client->account_index < 0) return reply(client, "ERR NOT_LOGGED_IN");
        printf("Logout fd=%d: %s\n", client->fd, accounts[client->account_index].username);
        client->account_index = -1;
        return reply(client, "OK LOGOUT");
    }
    if (strcmp(line, "QUIT") == 0) {
        client->closing = 1;
        return reply(client, "OK BYE");
    }
    fields = sscanf(line, "LOGIN %63s %63s %1s", user, password, extra);
    if (strncmp(line, "LOGIN ", 6) != 0 || fields != 2)
        return reply(client, "ERR BAD_REQUEST");
    if (client->account_index >= 0) return reply(client, "ERR ALREADY_LOGGED_IN");
    for (index = 0; index < account_count; ++index)
        if (strcmp(accounts[index].username, user) == 0) break;
    if (index == account_count) return reply(client, "ERR ACCOUNT_NOT_FOUND");
    account = &accounts[index];
    if (!account->active) return reply(client, "ERR ACCOUNT_LOCKED");
    if (strcmp(account->password, password) != 0) {
        ++account->failures;
        if (account->failures > 3) {
            account->active = 0;
            if (!save_accounts()) {
                account->active = 1;
                --account->failures;
                return reply(client, "ERR SERVER_STORAGE");
            }
            printf("LOCKED: %s after 4 wrong passwords; saved Status=0\n", account->username);
            return reply(client, "ERR ACCOUNT_LOCKED");
        }
        snprintf(response, sizeof(response), "ERR WRONG_PASSWORD %u/4", account->failures);
        return reply(client, response);
    }
    account->failures = 0;
    client->account_index = (int)index;
    printf("Login fd=%d: %s\n", client->fd, account->username);
    snprintf(response, sizeof(response), "OK LOGIN %s", account->username);
    return reply(client, response);
}

/* TCP may split a line into pieces or combine multiple lines in one recv(). */
static int receive_commands(Client *client) {
    char buffer[512];
    ssize_t count = recv(client->fd, buffer, sizeof(buffer), 0);
    ssize_t i;
    if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
        return 1;
    if (count <= 0) {
        if (count == 0 && client->output_used > client->output_sent) {
            client->closing = 1;
            return 1;
        }
        return 0;
    }
    for (i = 0; i < count && !client->closing; ++i) {
        unsigned char ch = (unsigned char)buffer[i];
        if (ch == '\n') {
            if (client->discarding) {
                if (!reply(client, "ERR BAD_REQUEST")) return 0;
            } else {
                if (client->used && client->line[client->used - 1] == '\r')
                    --client->used;
                client->line[client->used] = '\0';
                if (!handle_request(client, client->line)) return 0;
            }
            client->used = 0;
            client->discarding = 0;
        } else if (!client->discarding) {
            if (client->used == LINE_SIZE ||
                (ch < 32 && ch != '\r' && ch != '\t') || ch == 127)
                client->discarding = 1;
            else
                client->line[client->used++] = (char)ch;
        }
    }
    return 1;
}

static void accept_clients(int listener) {
    /* Limit accepts per cycle so existing clients also get serviced. */
    int accepted;
    for (accepted = 0; accepted < MAX_CLIENTS; ++accepted) {
        int fd = accept(listener, NULL, NULL), slot;
        if (fd < 0) {
            if (errno == EINTR) continue;
            if (errno != EAGAIN && errno != EWOULDBLOCK) perror("accept");
            return;
        }
        if (fd >= FD_SETSIZE || !nonblocking(fd)) { close(fd); continue; }
        for (slot = 0; slot < MAX_CLIENTS; ++slot)
            if (clients[slot].fd < 0) break;
        if (slot == MAX_CLIENTS) { close(fd); continue; }
        clients[slot].fd = fd;
        clients[slot].account_index = -1;
        if (!reply(&clients[slot], "OK CONNECTED")) close_client(&clients[slot]);
    }
}

int main(int argc, char **argv) {
    unsigned short port;
    int listener, reuse = 1, i, exit_status = 0;
    struct sockaddr_in address;
    struct sigaction action;
    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]);
        return 1;
    }
    if (!load_accounts()) return 1;
    setvbuf(stdout, NULL, _IOLBF, 0);
    signal(SIGPIPE, SIG_IGN);
    memset(&action, 0, sizeof(action));
    action.sa_handler = stop_server;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    for (i = 0; i < MAX_CLIENTS; ++i) {
        clients[i].fd = -1;
        clients[i].account_index = -1;
    }
    listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) { perror("socket"); return 1; }
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (listener >= FD_SETSIZE ||
        bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(listener, MAX_CLIENTS) < 0 || !nonblocking(listener)) {
        perror("bind/listen");
        close(listener);
        return 1;
    }
    printf("Le Quang Loi - 20235767 | HW7 Bai 2 TCP select() server | port %u\n",
           (unsigned)port);
    printf("Loaded %lu accounts; wrong password #4 locks the account.\n",
           (unsigned long)account_count);
    while (!stopping) {
        fd_set reads, writes;
        struct timeval timeout;
        int ready, max_fd = listener;
        FD_ZERO(&reads); FD_ZERO(&writes);
        FD_SET(listener, &reads);
        for (i = 0; i < MAX_CLIENTS; ++i) {
            Client *client = &clients[i];
            if (client->fd < 0) continue;
            if (!client->closing) FD_SET(client->fd, &reads);
            if (client->output_used > client->output_sent) FD_SET(client->fd, &writes);
            if (client->fd > max_fd) max_fd = client->fd;
        }
        timeout.tv_sec = 1; timeout.tv_usec = 0;
        ready = select(max_fd + 1, &reads, &writes, NULL, &timeout);
        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("select"); exit_status = 1; break;
        }
        /* Process existing sockets before accepting new descriptors. */
        for (i = 0; i < MAX_CLIENTS; ++i) {
            Client *client = &clients[i];
            if (client->fd < 0) continue;
            if (FD_ISSET(client->fd, &writes) && !flush_reply(client)) {
                close_client(client); continue;
            }
            if (!client->closing && FD_ISSET(client->fd, &reads) &&
                !receive_commands(client))
                close_client(client);
        }
        if (FD_ISSET(listener, &reads)) accept_clients(listener);
    }
    close(listener);
    for (i = 0; i < MAX_CLIENTS; ++i) close_client(&clients[i]);
    return exit_status;
}
