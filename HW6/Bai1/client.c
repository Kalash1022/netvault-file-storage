/* IT4062 HW6 Bai 1 - Le Quang Loi 20235767: TCP Caesar client. */
#include "protocol.h"

static const char *file_basename(const char *path) {
    const char *current = path, *last = path;
    while (*current) {
        if (*current == '/' || *current == '\\') last = current + 1;
        ++current;
    }
    return last;
}

static int choose_output(const char *path, int decrypt,
                         char *output, size_t capacity) {
    const char *base = file_basename(path);
    const char *suffix = decrypt ? ".dec" : ".enc";
    int number;
    FILE *existing;
    if (!*base || strlen(base) + strlen(suffix) + 16 >= capacity) return 0;
    for (number = 0; number < 10000; ++number) {
        if (number == 0)
            sprintf(output, "output/%s%s", base, suffix);
        else
            sprintf(output, "output/%s%s_%d", base, suffix, number);
        existing = fopen(output, "rb");
        if (!existing) return 1;
        fclose(existing);
    }
    return 0;
}

static void transfer(const char *ip, unsigned short port, int decrypt,
                     unsigned int key, const char *path) {
    FILE *input, *output = NULL;
    socket_t peer = INVALID_SOCKET;
    struct sockaddr_in address;
    unsigned char buffer[CHUNK_SIZE], opcode;
    unsigned short length;
    char key_text[4], output_path[4096];
    size_t count;
    int success = 0, output_created = 0;
    input = fopen(path, "rb");
    if (!input) { puts("Error: File not found"); return; }
    if (!choose_output(path, decrypt, output_path, sizeof(output_path))) {
        puts("Error: Cannot choose output file name"); fclose(input); return;
    }
    peer = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (peer == INVALID_SOCKET) { puts("Error: Cannot create socket"); goto cleanup; }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    parse_ipv4(ip, &address.sin_addr);
    address.sin_port = htons(port);
    if (connect(peer, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR) {
        puts("Error: Cannot connect to server"); goto cleanup;
    }
    sprintf(key_text, "%u", key);
    if (!send_packet(peer, decrypt ? OP_DECRYPT : OP_ENCRYPT,
                     key_text, (unsigned short)strlen(key_text))) goto cleanup;
    while ((count = fread(buffer, 1, sizeof(buffer), input)) != 0) {
        if (!send_packet(peer, OP_DATA, buffer, (unsigned short)count)) goto cleanup;
    }
    if (ferror(input) || !send_packet(peer, OP_DATA, NULL, 0)) goto cleanup;
    fclose(input); input = NULL;

    output = fopen(output_path, "wb");
    if (!output) { puts("Error: Cannot create output file"); goto cleanup; }
    output_created = 1;
    for (;;) {
        if (!receive_header(peer, &opcode, &length)) goto cleanup;
        if (opcode == OP_ERROR && length == 0) {
            puts("Error: Server failed to process file"); goto cleanup;
        }
        if (opcode != OP_DATA || length > CHUNK_SIZE) goto cleanup;
        if (length == 0) break;
        if (!receive_all(peer, buffer, length) ||
            fwrite(buffer, 1, length, output) != length) goto cleanup;
    }
    if (fclose(output) != 0) { output = NULL; goto cleanup; }
    output = NULL;
    success = 1;
    printf("Successful %s. Output: %s\n",
           decrypt ? "decryption" : "encryption", output_path);
cleanup:
    if (input) fclose(input);
    if (output) fclose(output);
    if (!success) {
        if (output_created) remove(output_path);
        puts("Transfer failed or interrupted");
    }
    if (peer != INVALID_SOCKET) CLOSE_SOCKET(peer);
}

int main(int argc, char **argv) {
    unsigned short port;
    struct in_addr ip;
    char choice[16], key_text[16], path[4096], *end;
    unsigned long key;
    int read_result, decrypt;
    if (argc != 3 || !parse_port(argv[2], &port) ||
        !parse_ipv4(argv[1], &ip)) {
        fprintf(stderr, "Usage: %s IP_Addr Port_Number\n", argv[0]); return 1;
    }
    if (!network_init()) return 1;
    if (!ensure_directory("output")) {
        puts("Cannot create output directory"); network_done(); return 1;
    }
    puts("Le Quang Loi - 20235767 | HW6 Bai 1 TCP Caesar client");
    for (;;) {
        puts("\n1. Encrypt file\n2. Decrypt file\n3. Exit");
        printf("Your choice: "); fflush(stdout);
        read_result = read_input(choice, sizeof(choice));
        if (read_result == 0 || strcmp(choice, "3") == 0) break;
        if (read_result < 0 ||
            (strcmp(choice, "1") != 0 && strcmp(choice, "2") != 0)) {
            puts("Invalid choice"); continue;
        }
        decrypt = strcmp(choice, "2") == 0;
        printf("Caesar key (0-25): "); fflush(stdout);
        read_result = read_input(key_text, sizeof(key_text));
        if (read_result == 0) break;
        errno = 0; key = strtoul(key_text, &end, 10);
        if (read_result < 0 || errno || !*key_text || *end ||
            key_text[0] == '-' || key > 25) {
            puts("Invalid key"); continue;
        }
        printf("Input file path: "); fflush(stdout);
        read_result = read_input(path, sizeof(path));
        if (read_result == 0) break;
        if (read_result < 0 || !*path) { puts("Invalid file path"); continue; }
        transfer(argv[1], port, decrypt, (unsigned int)key, path);
    }
    network_done(); return 0;
}
