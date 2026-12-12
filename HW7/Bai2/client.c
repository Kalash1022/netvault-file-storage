/* IT4062 HW7 Bai 2 - Le Quang Loi, MSSV 20235767. */
#include "common.h"

#define FIELD_SIZE 63
#define RESPONSE_SIZE 255

/* Read exactly one newline-terminated response even if TCP fragments it. */
static int receive_line(socket_t socket_fd, char *buffer, size_t capacity) {
    size_t used = 0;
    char ch;
    int count;
    while (used + 1 < capacity) {
        count = recv(socket_fd, &ch, 1, 0);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return 0;
        if (ch == '\n') {
            buffer[used] = '\0';
            return 1;
        }
        if (ch != '\r') buffer[used++] = ch;
    }
    return 0;
}

static const char *describe(const char *reply) {
    if (strncmp(reply, "OK LOGIN ", 9) == 0) return "Login successful";
    if (strcmp(reply, "OK LOGOUT") == 0) return "Logout successful";
    if (strcmp(reply, "ERR ALREADY_LOGGED_IN") == 0)
        return "You have already logged in on this client";
    if (strcmp(reply, "ERR ACCOUNT_NOT_FOUND") == 0)
        return "Account is not exist";
    if (strcmp(reply, "ERR ACCOUNT_LOCKED") == 0)
        return "Account is locked";
    if (strncmp(reply, "ERR WRONG_PASSWORD", 18) == 0)
        return "Wrong password";
    if (strcmp(reply, "ERR NOT_LOGGED_IN") == 0)
        return "You have not logged in";
    return reply;
}

int main(int argc, char **argv) {
    unsigned short port;
    struct in_addr ip;
    struct sockaddr_in address;
    socket_t server;
    char choice[16], username[FIELD_SIZE + 1], password[FIELD_SIZE + 1];
    char command[2 * FIELD_SIZE + 16], response[RESPONSE_SIZE + 1];
    int result;
    if (argc != 3 || !parse_port(argv[2], &port) ||
        !parse_ipv4(argv[1], &ip)) {
        fprintf(stderr, "Usage: %s IP_Addr Port_Number\n", argv[0]);
        return 1;
    }
    if (!network_init()) return 1;
    server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server == INVALID_SOCKET) { network_done(); return 1; }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr = ip;
    address.sin_port = htons(port);
    if (connect(server, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR ||
        !receive_line(server, response, sizeof(response))) {
        fprintf(stderr, "Cannot connect to server\n");
        CLOSE_SOCKET(server); network_done(); return 1;
    }
    if (strcmp(response, "OK CONNECTED") != 0) {
        fprintf(stderr, "%s\n", response);
        CLOSE_SOCKET(server); network_done(); return 1;
    }
    puts("Le Quang Loi - 20235767 | HW7 Bai 2 TCP select-server client");
    for (;;) {
        puts("\n1. Log in\n2. Log out\n3. Exit");
        printf("Your choice: "); fflush(stdout);
        result = read_input(choice, sizeof(choice));
        if (result == 0) break;
        if (result < 0) { puts("Invalid choice"); continue; }
        if (strcmp(choice, "1") == 0) {
            printf("User ID: "); fflush(stdout);
            result = read_input(username, sizeof(username));
            if (result == 0) break;
            if (result < 0 || !*username || strchr(username, ' ') ||
                strchr(username, '\t')) {
                puts("Invalid User ID (maximum 63 characters, no spaces)");
                continue;
            }
            printf("Password: "); fflush(stdout);
            result = read_input(password, sizeof(password));
            if (result == 0) break;
            if (result < 0 || !*password || strchr(password, ' ') ||
                strchr(password, '\t')) {
                puts("Invalid password (maximum 63 characters, no spaces)");
                continue;
            }
            sprintf(command, "LOGIN %s %s", username, password);
        } else if (strcmp(choice, "2") == 0) {
            strcpy(command, "LOGOUT");
        } else if (strcmp(choice, "3") == 0) {
            send_line(server, "QUIT");
            break;
        } else {
            puts("Invalid choice");
            continue;
        }
        if (!send_line(server, command) ||
            !receive_line(server, response, sizeof(response))) {
            puts("Connection to server was lost");
            CLOSE_SOCKET(server); network_done(); return 1;
        }
        printf("%s", describe(response));
        if (strncmp(response, "OK LOGIN ", 9) == 0)
            printf(": %s", response + 9);
        if (strncmp(response, "ERR WRONG_PASSWORD ", 19) == 0)
            printf(" (%s)", response + 19);
        putchar('\n');
    }
    CLOSE_SOCKET(server);
    network_done();
    return 0;
}
