/* IT4062 HW6 Bai 2 - Le Quang Loi 20235767.
 * POSIX fork() server; account/attempt state is shared via locked files.
 */
#include "common.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_ACCOUNTS 256
#define FIELD_SIZE 63
#define LINE_SIZE 255

typedef struct {
    char username[FIELD_SIZE + 1];
    char password[FIELD_SIZE + 1];
    int active;
    unsigned int failures;
} Account;

typedef struct {
    socket_t socket_fd;
    int logged_in;
    char username[FIELD_SIZE + 1];
} Session;

static Account accounts[MAX_ACCOUNTS];
static size_t account_count;

static int load_accounts(void) {
    FILE *file = fopen("account.txt", "r");
    char line[256], username[FIELD_SIZE + 1], password[FIELD_SIZE + 1];
    char status[2], extra[2];
    int fields;
    size_t i;
    if (!file) return 0;
    account_count = 0;
    while (fgets(line, sizeof(line), file)) {
        if (!strchr(line, '\n') && !feof(file)) { fclose(file); return 0; }
        fields = sscanf(line, "%63s %63s %1s %1s", username, password,
                        status, extra);
        if (fields == EOF) continue;
        if (fields != 3 || (status[0] != '0' && status[0] != '1') ||
            account_count == MAX_ACCOUNTS) { fclose(file); return 0; }
        for (i = 0; i < account_count; ++i)
            if (strcmp(accounts[i].username, username) == 0) {
                fclose(file); return 0;
            }
        strcpy(accounts[account_count].username, username);
        strcpy(accounts[account_count].password, password);
        accounts[account_count].active = status[0] - '0';
        accounts[account_count].failures = 0;
        ++account_count;
    }
    {
        int success = !ferror(file);
        if (fclose(file) != 0) success = 0;
        return success;
    }
}

static int load_failures(void) {
    FILE *file = fopen("attempts.txt", "r");
    char username[FIELD_SIZE + 1];
    unsigned int failures;
    size_t i;
    if (!file) return errno == ENOENT;
    while (fscanf(file, "%63s %u", username, &failures) == 2) {
        for (i = 0; i < account_count; ++i)
            if (strcmp(accounts[i].username, username) == 0) {
                accounts[i].failures = failures;
                break;
            }
    }
    {
        int success = !ferror(file);
        if (fclose(file) != 0) success = 0;
        return success;
    }
}

static int save_file(const char *destination, int is_attempt_file) {
    char temporary[64];
    FILE *file;
    size_t i;
    int success = 1;
    sprintf(temporary, "%s.%ld.tmp", destination, (long)getpid());
    file = fopen(temporary, "wb");
    if (!file) return 0;
    for (i = 0; i < account_count; ++i) {
        int result;
        if (is_attempt_file)
            result = fprintf(file, "%s %u\n", accounts[i].username,
                             accounts[i].failures);
        else
            result = fprintf(file, "%s %s %d\n", accounts[i].username,
                             accounts[i].password, accounts[i].active);
        if (result < 0) { success = 0; break; }
    }
    if (fflush(file) != 0) success = 0;
    if (fclose(file) != 0) success = 0;
    if (success && rename(temporary, destination) != 0) success = 0;
    if (!success) remove(temporary);
    return success;
}

static int acquire_lock(void) {
    int fd = open("auth.lock", O_CREAT | O_RDWR, 0600);
    struct flock lock;
    if (fd < 0) return -1;
    memset(&lock, 0, sizeof(lock));
    lock.l_type = F_WRLCK;
    lock.l_whence = SEEK_SET;
    while (fcntl(fd, F_SETLKW, &lock) == -1) {
        if (errno != EINTR) { close(fd); return -1; }
    }
    return fd; /* Closing this descriptor releases the lock. */
}

static int find_account(const char *username) {
    size_t i;
    for (i = 0; i < account_count; ++i)
        if (strcmp(accounts[i].username, username) == 0) return (int)i;
    return -1;
}

static int handle_request(Session *session, char *request) {
    char username[FIELD_SIZE + 1], password[FIELD_SIZE + 1], extra[2];
    char response[128];
    int index, lock_fd;
    Account *account;
    if (strcmp(request, "QUIT") == 0) {
        send_line(session->socket_fd, "OK BYE");
        return 0;
    }
    if (strcmp(request, "LOGOUT") == 0) {
        if (!session->logged_in)
            return send_line(session->socket_fd, "ERR NOT_LOGGED_IN");
        session->logged_in = 0;
        session->username[0] = '\0';
        return send_line(session->socket_fd, "OK LOGOUT");
    }
    if (strncmp(request, "LOGIN ", 6) != 0 ||
        sscanf(request, "LOGIN %63s %63s %1s", username, password,
               extra) != 2)
        return send_line(session->socket_fd, "ERR BAD_REQUEST");
    if (session->logged_in)
        return send_line(session->socket_fd, "ERR ALREADY_LOGGED_IN");

    lock_fd = acquire_lock();
    if (lock_fd < 0) return send_line(session->socket_fd, "ERR SERVER_STORAGE");
    if (!load_accounts() || !load_failures()) {
        close(lock_fd);
        return send_line(session->socket_fd, "ERR SERVER_STORAGE");
    }
    index = find_account(username);
    if (index < 0) strcpy(response, "ERR ACCOUNT_NOT_FOUND");
    else {
        account = &accounts[index];
        if (!account->active) strcpy(response, "ERR ACCOUNT_LOCKED");
        else if (strcmp(account->password, password) != 0) {
            ++account->failures;
            if (account->failures > 3) {
                account->active = 0;
                if (save_file("account.txt", 0) &&
                    save_file("attempts.txt", 1))
                    strcpy(response, "ERR ACCOUNT_LOCKED");
                else strcpy(response, "ERR SERVER_STORAGE");
            } else if (save_file("attempts.txt", 1)) {
                sprintf(response, "ERR WRONG_PASSWORD %u/4", account->failures);
            } else strcpy(response, "ERR SERVER_STORAGE");
        } else {
            account->failures = 0;
            if (save_file("attempts.txt", 1)) {
                session->logged_in = 1;
                strcpy(session->username, username);
                sprintf(response, "OK LOGIN %s", username);
            } else strcpy(response, "ERR SERVER_STORAGE");
        }
    }
    close(lock_fd);
    return send_line(session->socket_fd, response);
}

/* recv(...,1) naturally joins fragmented bytes and separates coalesced lines. */
static int receive_line(socket_t socket_fd, char *line, size_t capacity) {
    size_t used = 0;
    int overlong = 0;
    char ch;
    int count;
    for (;;) {
        count = recv(socket_fd, &ch, 1, 0);
        if (count <= 0) return 0;
        if (ch == '\n') {
            if (overlong) return -1;
            if (used && line[used - 1] == '\r') --used;
            line[used] = '\0';
            return 1;
        }
        if (used + 1 >= capacity) overlong = 1;
        else if (!overlong) line[used++] = ch;
    }
}

static void serve_client(socket_t socket_fd) {
    Session session;
    char request[LINE_SIZE + 1];
    int read_result;
    session.socket_fd = socket_fd;
    session.logged_in = 0;
    session.username[0] = '\0';
    if (!send_line(socket_fd, "OK CONNECTED")) return;
    while ((read_result = receive_line(socket_fd, request, sizeof(request))) != 0) {
        if (read_result < 0) {
            if (!send_line(socket_fd, "ERR BAD_REQUEST")) break;
            continue;
        }
        if (!handle_request(&session, request)) break;
    }
}

int main(int argc, char **argv) {
    unsigned short port;
    socket_t listener, peer;
    struct sockaddr_in address;
    pid_t child;
    int reuse = 1;
    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]); return 1;
    }
    if (!load_accounts() || !network_init()) {
        fprintf(stderr, "Cannot read account.txt or initialize network\n"); return 1;
    }
    signal(SIGCHLD, SIG_IGN); /* Automatically reap completed children. */
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) return 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   &reuse, sizeof(reuse)) == SOCKET_ERROR) {
        perror("setsockopt"); CLOSE_SOCKET(listener); return 1;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR ||
        listen(listener, 16) == SOCKET_ERROR) {
        fprintf(stderr, "Cannot bind/listen on port %u\n", (unsigned)port);
        CLOSE_SOCKET(listener); return 1;
    }
    printf("Le Quang Loi - 20235767 | HW6 Bai 2 fork server | port %u\n",
           (unsigned)port);
    fflush(stdout);
    for (;;) {
        peer = accept(listener, NULL, NULL);
        if (peer == INVALID_SOCKET) {
            if (errno != EINTR) perror("accept");
            continue;
        }
        child = fork();
        if (child < 0) { perror("fork"); CLOSE_SOCKET(peer); continue; }
        if (child == 0) {
            CLOSE_SOCKET(listener);
            serve_client(peer);
            CLOSE_SOCKET(peer);
            _exit(0);
        }
        CLOSE_SOCKET(peer);
    }
}
