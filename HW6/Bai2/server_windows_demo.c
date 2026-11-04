/* IT4062 HW6 Bai 2 - Windows demo - Le Quang Loi, MSSV 20235767.
 * Windows has no fork(); this select() fallback demonstrates behavior only.
 * The graded POSIX fork() implementation is server.c.
 */
#include "common.h"

#define MAX_ACCOUNTS 256
#define MAX_CLIENTS 32
#define FIELD_SIZE 63
#define LINE_SIZE 255
#define ACCOUNT_FILE "account.txt"

typedef struct {
    char username[FIELD_SIZE + 1];
    char password[FIELD_SIZE + 1];
    int active;
    unsigned int failures;
} Account;

typedef struct {
    socket_t socket_fd;
    char line[LINE_SIZE + 1];
    size_t used;
    int discarding;
    int account_index;
} Client;

static Account accounts[MAX_ACCOUNTS];
static size_t account_count;
static Client clients[MAX_CLIENTS];

static int load_accounts(void) {
    FILE *file = fopen(ACCOUNT_FILE, "r");
    char line[256], user[FIELD_SIZE + 1], password[FIELD_SIZE + 1];
    char status[2], extra[2];
    size_t i;
    int fields;
    if (!file) {
        perror("Cannot open account.txt");
        return 0;
    }
    while (fgets(line, sizeof(line), file)) {
        if (!strchr(line, '\n') && !feof(file)) {
            fprintf(stderr, "Account line too long\n");
            fclose(file);
            return 0;
        }
        fields = sscanf(line, "%63s %63s %1s %1s", user, password,
                        status, extra);
        if (fields == EOF) continue;
        if (fields != 3 || (status[0] != '0' && status[0] != '1') ||
            account_count == MAX_ACCOUNTS) {
            fprintf(stderr, "Invalid account.txt line\n");
            fclose(file);
            return 0;
        }
        for (i = 0; i < account_count; ++i) {
            if (strcmp(accounts[i].username, user) == 0) {
                fprintf(stderr, "Duplicate username in account.txt\n");
                fclose(file);
                return 0;
            }
        }
        strcpy(accounts[account_count].username, user);
        strcpy(accounts[account_count].password, password);
        accounts[account_count].active = status[0] - '0';
        accounts[account_count].failures = 0;
        ++account_count;
    }
    {
        int success = !ferror(file);
        if (fclose(file) != 0) success = 0;
        if (!success) {
        fprintf(stderr, "Cannot read account.txt\n");
        return 0;
        }
    }
    return 1;
}

/* Write to a temporary file, then replace account.txt after a successful flush. */
static int save_accounts(void) {
    FILE *file;
    size_t i;
    const char *temporary = "account.txt.tmp";
    file = fopen(temporary, "wb");
    if (!file) return 0;
    for (i = 0; i < account_count; ++i) {
        if (fprintf(file, "%s %s %d\n", accounts[i].username,
                    accounts[i].password, accounts[i].active) < 0) {
            fclose(file); remove(temporary); return 0;
        }
    }
    {
        int success = fflush(file) == 0;
        if (fclose(file) != 0) success = 0;
        if (!success) {
        remove(temporary); return 0;
        }
    }
#ifdef _WIN32
    if (!MoveFileExA(temporary, ACCOUNT_FILE,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        remove(temporary); return 0;
    }
#else
    if (rename(temporary, ACCOUNT_FILE) != 0) {
        remove(temporary); return 0;
    }
#endif
    return 1;
}

static void close_client(Client *client) {
    if (client->socket_fd != INVALID_SOCKET) {
        CLOSE_SOCKET(client->socket_fd);
        client->socket_fd = INVALID_SOCKET;
    }
    client->account_index = -1;
    client->used = 0;
    client->discarding = 0;
}

static int find_account(const char *username) {
    size_t i;
    for (i = 0; i < account_count; ++i)
        if (strcmp(accounts[i].username, username) == 0) return (int)i;
    return -1;
}

static int handle_request(Client *client, char *request) {
    char username[FIELD_SIZE + 1], password[FIELD_SIZE + 1], extra[2];
    char response[128];
    int index, fields;
    Account *account;

    if (strcmp(request, "LOGOUT") == 0) {
        if (client->account_index < 0)
            return send_line(client->socket_fd, "ERR NOT_LOGGED_IN");
        printf("Logout: %s\n", accounts[client->account_index].username);
        client->account_index = -1;
        return send_line(client->socket_fd, "OK LOGOUT");
    }
    if (strcmp(request, "QUIT") == 0) {
        send_line(client->socket_fd, "OK BYE");
        return 0;
    }
    fields = sscanf(request, "LOGIN %63s %63s %1s", username,
                    password, extra);
    if (fields != 2 || strncmp(request, "LOGIN ", 6) != 0)
        return send_line(client->socket_fd, "ERR BAD_REQUEST");
    if (client->account_index >= 0)
        return send_line(client->socket_fd, "ERR ALREADY_LOGGED_IN");
    index = find_account(username);
    if (index < 0)
        return send_line(client->socket_fd, "ERR ACCOUNT_NOT_FOUND");
    account = &accounts[index];
    if (!account->active)
        return send_line(client->socket_fd, "ERR ACCOUNT_LOCKED");
    if (strcmp(account->password, password) != 0) {
        ++account->failures;
        if (account->failures > 3) {
            account->active = 0;
            if (!save_accounts()) {
                account->active = 1;
                --account->failures;
                perror("Cannot persist account lock");
                return send_line(client->socket_fd, "ERR SERVER_STORAGE");
            }
            printf("Account locked after %u failed attempts: %s\n",
                   account->failures, account->username);
            return send_line(client->socket_fd, "ERR ACCOUNT_LOCKED");
        }
        sprintf(response, "ERR WRONG_PASSWORD %u/4", account->failures);
        return send_line(client->socket_fd, response);
    }
    account->failures = 0;
    client->account_index = index;
    printf("Login: %s\n", account->username);
    sprintf(response, "OK LOGIN %s", account->username);
    return send_line(client->socket_fd, response);
}

/* A TCP recv can contain a fragment or several commands. Parse complete lines. */
static int receive_commands(Client *client) {
    char buffer[512];
    int received, i;
    received = recv(client->socket_fd, buffer, sizeof(buffer), 0);
    if (received <= 0) return 0;
    for (i = 0; i < received; ++i) {
        char ch = buffer[i];
        if (ch == '\n') {
            if (client->discarding) {
                client->discarding = 0;
                client->used = 0;
                if (!send_line(client->socket_fd, "ERR BAD_REQUEST")) return 0;
            } else {
                if (client->used && client->line[client->used - 1] == '\r')
                    --client->used;
                client->line[client->used] = '\0';
                if (!handle_request(client, client->line)) return 0;
                client->used = 0;
            }
        } else if (!client->discarding) {
            if (client->used == LINE_SIZE) client->discarding = 1;
            else client->line[client->used++] = ch;
        }
    }
    return 1;
}

int main(int argc, char **argv) {
    unsigned short port;
    socket_t server;
    struct sockaddr_in address;
    fd_set read_set;
    int i, ready, slot;
#ifndef _WIN32
    int max_fd;
#endif
    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]);
        return 1;
    }
    if (!load_accounts() || !network_init()) return 1;
    for (i = 0; i < MAX_CLIENTS; ++i) {
        clients[i].socket_fd = INVALID_SOCKET;
        clients[i].account_index = -1;
    }
    server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server == INVALID_SOCKET) { network_done(); return 1; }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(server, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR ||
        listen(server, 16) == SOCKET_ERROR) {
        fprintf(stderr, "Cannot bind/listen on port %u\n", (unsigned)port);
        CLOSE_SOCKET(server); network_done(); return 1;
    }
    printf("Le Quang Loi - 20235767 | HW6 Bai 2 Windows demo (select, not fork) | port %u\n", (unsigned)port);
    printf("Loaded %lu accounts from account.txt\n", (unsigned long)account_count);
    fflush(stdout);
    for (;;) {
        FD_ZERO(&read_set);
        FD_SET(server, &read_set);
#ifndef _WIN32
        max_fd = (int)server;
#endif
        for (i = 0; i < MAX_CLIENTS; ++i) {
            if (clients[i].socket_fd != INVALID_SOCKET) {
                FD_SET(clients[i].socket_fd, &read_set);
#ifndef _WIN32
                if ((int)clients[i].socket_fd > max_fd)
                    max_fd = (int)clients[i].socket_fd;
#endif
            }
        }
#ifdef _WIN32
        ready = select(0, &read_set, NULL, NULL, NULL);
#else
        ready = select(max_fd + 1, &read_set, NULL, NULL, NULL);
#endif
        if (ready == SOCKET_ERROR) { fprintf(stderr, "select failed\n"); break; }
        if (FD_ISSET(server, &read_set)) {
            socket_t peer = accept(server, NULL, NULL);
            if (peer != INVALID_SOCKET) {
                slot = -1;
                for (i = 0; i < MAX_CLIENTS; ++i)
                    if (clients[i].socket_fd == INVALID_SOCKET) { slot = i; break; }
                if (slot < 0) { send_line(peer, "ERR SERVER_FULL"); CLOSE_SOCKET(peer); }
                else {
                    clients[slot].socket_fd = peer;
                    clients[slot].used = 0;
                    clients[slot].discarding = 0;
                    clients[slot].account_index = -1;
                    send_line(peer, "OK CONNECTED");
                }
            }
        }
        for (i = 0; i < MAX_CLIENTS; ++i)
            if (clients[i].socket_fd != INVALID_SOCKET &&
                FD_ISSET(clients[i].socket_fd, &read_set) &&
                !receive_commands(&clients[i]))
                close_client(&clients[i]);
    }
    CLOSE_SOCKET(server);
    for (i = 0; i < MAX_CLIENTS; ++i) close_client(&clients[i]);
    network_done();
    return 1;
}
