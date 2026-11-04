/* IT4062 - Bai tap tuan 1: Quan ly tai khoan nguoi dung.
 * Sinh vien: Le Quang Loi - MSSV: 20235767
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#ifndef STUDENT_ID
#define STUDENT_ID "20235767"
#endif

#define INPUT_SIZE 4096
#define USERNAME_SIZE 256
#define PATH_SIZE 4096

/* Doc ca dong; loai bo newline va phat hien du lieu qua dai. */
static int read_line(FILE *stream, char *buffer, size_t size)
{
    size_t length;
    int ch;
    if (fgets(buffer, (int)size, stream) == NULL)
        return ferror(stream) ? -2 : 0;
    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[--length] = '\0';
    } else {
        ch = fgetc(stream);
        if (ch != '\n' && ch != EOF) {
            while ((ch = fgetc(stream)) != '\n' && ch != EOF) { }
            return -1;
        }
        if (ferror(stream)) return -2;
    }
    if (length > 0 && buffer[length - 1] == '\r')
        buffer[length - 1] = '\0';
    return 1;
}

/* Tao duong dan du lieu canh file thuc thi khi chay bang duong dan. */
static int data_path(char *output, size_t size,
                     const char *executable, const char *filename)
{
    const char *p, *separator = NULL;
    size_t prefix;
    for (p = executable; *p != '\0'; ++p)
        if (*p == '/' || *p == '\\') separator = p;
    prefix = separator ? (size_t)(separator - executable + 1) : 0;
    if (prefix + strlen(filename) >= size) return 0;
    memcpy(output, executable, prefix);
    strcpy(output + prefix, filename);
    return 1;
}

/* Tra ve 1: hoat dong, 0: khoa, -1: khong ton tai, -2: loi file. */
static int account_status(const char *path, const char *username)
{
    FILE *file = fopen(path, "r");
    char line[INPUT_SIZE], name[USERNAME_SIZE], status[16], extra[2];
    int result = -1, read_result, fields;
    if (file == NULL) {
        perror("Cannot open account.txt");
        return -2;
    }
    while ((read_result = read_line(file, line, sizeof(line))) != 0) {
        if (read_result < 0) { result = -2; break; }
        fields = sscanf(line, "%255s %15s %1s", name, status, extra);
        if (fields == EOF) continue; /* Cho phep dong trong. */
        if (fields != 2 || (strcmp(status, "0") != 0 &&
                            strcmp(status, "1") != 0)) {
            result = -2;
            break;
        }
        if (strcmp(name, username) == 0) result = status[0] - '0';
    }
    if (fclose(file) != 0) result = -2;
    if (result == -2) fprintf(stderr, "Cannot read valid account data.\n");
    return result;
}

/* Ghi va flush moi yeu cau de phat hien loi ghi ngay lap tuc. */
static int write_log(FILE *file, time_t received_at, int choice,
                     const char *value, int success)
{
    char timestamp[32];
    struct tm *local = localtime(&received_at);
    if (local == NULL || strftime(timestamp, sizeof(timestamp),
                                 "%d/%m/%Y %H:%M:%S", local) == 0) {
        fprintf(stderr, "Cannot format request time.\n");
        return 0;
    }
    if (fprintf(file, "[%s] $ %d $ %s $ %s\n", timestamp,
                choice, value, success ? "+OK" : "-ERR") < 0 ||
        fflush(file) != 0) {
        perror("Cannot write log");
        return 0;
    }
    return 1;
}

/* Dang nhap chi thay doi phien khi tai khoan hop le. */
static int log_in(const char *path, const char *username, char *current_user)
{
    int status;
    if (current_user[0] != '\0') {
        puts("You have already logged in");
        return 0;
    }
    status = account_status(path, username);
    if (status == -2) puts("Login failed: account file error");
    else if (status == -1) puts("Account is not exist");
    else if (status == 0) puts("Account is banned");
    else {
        /* Ten duoc tim thay trong file luon ngan hon USERNAME_SIZE. */
        strcpy(current_user, username);
        printf("Hello %s\n", current_user);
        return 1;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    char account_path[PATH_SIZE], log_path[PATH_SIZE];
    char input[INPUT_SIZE], value[INPUT_SIZE];
    char current_user[USERNAME_SIZE] = "";
    FILE *log_file;
    int choice, success, read_result, exit_code = EXIT_SUCCESS;
    time_t received_at;
    const char *executable = argc > 0 ? argv[0] : "";

    if (!data_path(account_path, sizeof(account_path), executable, "account.txt") ||
        !data_path(log_path, sizeof(log_path), executable,
                   "log_" STUDENT_ID ".txt")) {
        fprintf(stderr, "Data path is too long.\n");
        return EXIT_FAILURE;
    }
    log_file = fopen(log_path, "a");
    if (log_file == NULL) {
        perror("Cannot open log file");
        return EXIT_FAILURE;
    }

    for (;;) {
        puts("\n1. Log in\n2. Post message\n3. Logout\n4. Exit");
        printf("Your choice: ");
        fflush(stdout);
        read_result = read_line(stdin, input, sizeof(input));
        if (read_result == 0) break;
        if (read_result == -2) { exit_code = EXIT_FAILURE; break; }
        /* Chi chap nhan mot chu so 1..4, cho phep khoang trang. */
        {
            char *p = input;
            while (isspace((unsigned char)*p)) ++p;
            choice = *p >= '1' && *p <= '4' ? *p++ - '0' : 0;
            while (isspace((unsigned char)*p)) ++p;
            if (read_result < 0 || choice == 0 || *p != '\0') {
                puts("Invalid choice. Please enter 1-4.");
                continue;
            }
        }
        received_at = time(NULL);
        value[0] = '\0';
        success = 0;
        if (choice == 1 || choice == 2) {
            printf("%s", choice == 1 ? "Username: " : "Post message: ");
            fflush(stdout);
            read_result = read_line(stdin, value, sizeof(value));
            if (read_result <= 0) {
                puts("Input error or input too long; request failed.");
                if (!write_log(log_file, received_at, choice,
                               "<input error>", 0)) {
                    exit_code = EXIT_FAILURE;
                    break;
                }
                if (read_result == 0) break;
                if (read_result == -2) { exit_code = EXIT_FAILURE; break; }
                continue;
            }
        }
        switch (choice) {
        case 1:
            success = log_in(account_path, value, current_user);
            break;
        case 2:
            success = current_user[0] != '\0';
            puts(success ? "Successful post" : "You have not logged in.");
            break;
        case 3:
            success = current_user[0] != '\0';
            puts(success ? "Successful log out" : "You have not logged in.");
            if (success) current_user[0] = '\0';
            break;
        case 4:
            success = 1;
            puts("Goodbye!");
            break;
        }
        if (!write_log(log_file, received_at, choice, value, success)) {
            exit_code = EXIT_FAILURE;
            break;
        }
        if (choice == 4) break;
    }
    if (fclose(log_file) != 0) {
        perror("Cannot close log file");
        exit_code = EXIT_FAILURE;
    }
    return exit_code;
}
