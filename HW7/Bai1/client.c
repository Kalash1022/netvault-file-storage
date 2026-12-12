#define _POSIX_C_SOURCE 200809L
/* IT4062 HW7 Bai 1 - TCP Caesar file client. */
#include "protocol.h"

static const char *base_name(const char *path) {
    const char *result = path;
    const char *cursor;
    for (cursor = path; *cursor; ++cursor)
        if (*cursor == '/' || *cursor == '\\') result = cursor + 1;
    return result;
}

static int choose_output_path(const char *input_path, int decrypt,
                              char *output_path, size_t capacity) {
    const char *name = base_name(input_path);
    const char *suffix = decrypt ? ".dec" : ".enc";
    size_t needed = strlen(name) + strlen(suffix) + 32;
    int index;

    if (!*name || needed > capacity) return 0;
    for (index = 0; index < 10000; ++index) {
        int written;
        if (index == 0)
            written = snprintf(output_path, capacity, "output/%s%s",
                               name, suffix);
        else
            written = snprintf(output_path, capacity, "output/%s%s_%d",
                               name, suffix, index);
        if (written < 0 || (size_t)written >= capacity) return 0;
        if (access(output_path, F_OK) != 0) return 1;
    }
    return 0;
}

static void transfer_file(const char *ip_text, unsigned short port,
                          int decrypt, unsigned int key,
                          const char *input_path) {
    FILE *input = NULL;
    FILE *output = NULL;
    int socket_fd = -1;
    int output_created = 0;
    int success = 0;
    struct sockaddr_in server_address;
    unsigned char buffer[MAX_PAYLOAD];
    unsigned char opcode;
    unsigned short length;
    char key_text[4];
    char output_path[4096];
    size_t count;

    input = fopen(input_path, "rb");
    if (!input) {
        printf("Error: Cannot open input file: %s\n", input_path);
        return;
    }
    if (!choose_output_path(input_path, decrypt, output_path,
                            sizeof(output_path))) {
        puts("Error: Cannot choose output file name");
        fclose(input);
        return;
    }

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        perror("socket");
        goto cleanup;
    }
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(port);
    if (inet_pton(AF_INET, ip_text, &server_address.sin_addr) != 1) {
        puts("Error: Invalid IPv4 address");
        goto cleanup;
    }
    if (connect(socket_fd, (struct sockaddr *)&server_address,
                sizeof(server_address)) < 0) {
        perror("connect");
        goto cleanup;
    }

    snprintf(key_text, sizeof(key_text), "%u", key);
    if (!send_packet(socket_fd, decrypt ? OP_DECRYPT : OP_ENCRYPT,
                     key_text, (unsigned short)strlen(key_text)))
        goto cleanup;
    while ((count = fread(buffer, 1, CHUNK_SIZE, input)) > 0) {
        if (!send_packet(socket_fd, OP_DATA, buffer, (unsigned short)count))
            goto cleanup;
    }
    if (ferror(input) || !send_packet(socket_fd, OP_DATA, NULL, 0))
        goto cleanup;
    fclose(input);
    input = NULL;

    for (;;) {
        if (!receive_header(socket_fd, &opcode, &length)) goto cleanup;
        if (opcode == OP_ERROR && length == 0) {
            puts("Error: Server failed to process the file");
            goto cleanup;
        }
        if (opcode != OP_DATA) {
            puts("Error: Invalid response from server");
            goto cleanup;
        }
        if (!output) {
            if (!ensure_directory("output")) {
                puts("Error: Cannot create output directory");
                goto cleanup;
            }
            output = fopen(output_path, "wb");
            if (!output) {
                puts("Error: Cannot create output file");
                goto cleanup;
            }
            output_created = 1;
        }
        if (length == 0) break;
        if (!receive_all(socket_fd, buffer, length) ||
            fwrite(buffer, 1, length, output) != length)
            goto cleanup;
    }

    if (fclose(output) != 0) {
        output = NULL;
        goto cleanup;
    }
    output = NULL;
    success = 1;
    printf("Successful %s. Output: %s\n",
           decrypt ? "decryption" : "encryption", output_path);

cleanup:
    if (input) fclose(input);
    if (output) fclose(output);
    if (!success) {
        if (output_created) unlink(output_path);
        puts("Transfer failed or interrupted");
    }
    if (socket_fd >= 0) close(socket_fd);
}

int main(int argc, char **argv) {
    unsigned short port;
    char choice[16];
    char key_text[16];
    char input_path[4096];
    char *end;
    unsigned long key;
    int read_status;
    int decrypt;

    if (argc != 3 || !parse_port(argv[2], &port)) {
        fprintf(stderr, "Usage: %s IP_Addr Port_Number\n", argv[0]);
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);
    puts("Le Quang Loi - 20235767 | HW7 Bai 1 TCP Caesar client");
    for (;;) {
        puts("\n1. Encrypt file\n2. Decrypt file\n3. Exit");
        printf("Your choice: ");
        fflush(stdout);
        read_status = read_input(choice, sizeof(choice));
        if (read_status == 0 || strcmp(choice, "3") == 0) break;
        if (read_status < 0 ||
            (strcmp(choice, "1") != 0 && strcmp(choice, "2") != 0)) {
            puts("Invalid choice");
            continue;
        }
        decrypt = strcmp(choice, "2") == 0;
        printf("Caesar key (0-25): ");
        fflush(stdout);
        read_status = read_input(key_text, sizeof(key_text));
        if (read_status == 0) break;
        errno = 0;
        key = strtoul(key_text, &end, 10);
        if (read_status < 0 || errno || !*key_text || *end ||
            key_text[0] == '-' || key > 25) {
            puts("Invalid key");
            continue;
        }
        printf("Input file path: ");
        fflush(stdout);
        read_status = read_input(input_path, sizeof(input_path));
        if (read_status == 0) break;
        if (read_status < 0 || !*input_path) {
            puts("Invalid file path");
            continue;
        }
        transfer_file(argv[1], port, decrypt, (unsigned int)key, input_path);
    }
    return 0;
}