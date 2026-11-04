/* IT4062 HW6 Bai 1 - Le Quang Loi 20235767: threaded TCP Caesar server. */
#include "protocol.h"

typedef struct {
    socket_t socket_fd;
    unsigned long serial;
    unsigned long start_time;
} Job;

static int transform_file(const char *source, const char *target,
                          unsigned int key, int decrypt) {
    FILE *input = fopen(source, "rb");
    FILE *output;
    unsigned char buffer[CHUNK_SIZE];
    size_t count, i;
    int success = 1;
    if (!input) return 0;
    output = fopen(target, "wb");
    if (!output) { fclose(input); return 0; }
    while ((count = fread(buffer, 1, sizeof(buffer), input)) != 0) {
        for (i = 0; i < count; ++i)
            buffer[i] = caesar_byte(buffer[i], key, decrypt);
        if (fwrite(buffer, 1, count, output) != count) { success = 0; break; }
    }
    if (ferror(input)) success = 0;
    if (fclose(input) != 0) success = 0;
    if (fclose(output) != 0) success = 0;
    return success;
}

static void process_job(Job *job) {
    socket_t peer = job->socket_fd;
    unsigned char opcode, buffer[CHUNK_SIZE];
    unsigned short length;
    char source[128], target[128], key_text[8], *end;
    unsigned long key;
    int success = 0, source_open = 0;
    FILE *input = NULL, *result = NULL;
    size_t count;
    sprintf(source, "server_files/in_%lu_%lu_%lu.tmp",
            job->start_time, job->serial, (unsigned long)peer);
    sprintf(target, "server_files/out_%lu_%lu_%lu.tmp",
            job->start_time, job->serial, (unsigned long)peer);
    if (!receive_header(peer, &opcode, &length) ||
        (opcode != OP_ENCRYPT && opcode != OP_DECRYPT) ||
        length == 0 || length > 2 ||
        !receive_all(peer, key_text, length)) goto cleanup;
    key_text[length] = '\0';
    errno = 0;
    key = strtoul(key_text, &end, 10);
    if (errno || *end || key > 25 || key_text[0] == '-') goto cleanup;

    input = fopen(source, "wb");
    if (!input) goto cleanup;
    source_open = 1;
    for (;;) {
        if (!receive_header(peer, &buffer[0], &length) ||
            buffer[0] != OP_DATA || length > CHUNK_SIZE) goto cleanup;
        if (length == 0) break;
        if (!receive_all(peer, buffer, length) ||
            fwrite(buffer, 1, length, input) != length) goto cleanup;
    }
    if (fclose(input) != 0) { input = NULL; goto cleanup; }
    input = NULL;
    if (!transform_file(source, target, (unsigned int)key,
                        opcode == OP_DECRYPT)) goto cleanup;
    result = fopen(target, "rb");
    if (!result) goto cleanup;
    while ((count = fread(buffer, 1, sizeof(buffer), result)) != 0) {
        if (!send_packet(peer, OP_DATA, buffer, (unsigned short)count)) goto cleanup;
    }
    if (ferror(result) || !send_packet(peer, OP_DATA, NULL, 0)) goto cleanup;
    success = 1;
cleanup:
    if (!success) send_packet(peer, OP_ERROR, NULL, 0);
    if (input) fclose(input);
    if (result) fclose(result);
    if (source_open) remove(source);
    remove(target);
    printf("Request %lu: %s\n", job->serial,
           success ? "completed" : "failed or disconnected");
    fflush(stdout);
    CLOSE_SOCKET(peer);
    free(job);
}

#ifdef _WIN32
static unsigned __stdcall worker(void *arg) {
    process_job((Job *)arg);
    return 0;
}
#else
static void *worker(void *arg) {
    process_job((Job *)arg);
    return NULL;
}
#endif

int main(int argc, char **argv) {
    unsigned short port;
    struct sockaddr_in address;
    socket_t listener, peer;
    unsigned long serial = 0;
    unsigned long start_time = (unsigned long)time(NULL);
    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s Port_Number\n", argv[0]);
        return 1;
    }
    if (!ensure_directory("server_files") || !network_init()) {
        fprintf(stderr, "Cannot initialize server\n"); return 1;
    }
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) { network_done(); return 1; }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR ||
        listen(listener, 16) == SOCKET_ERROR) {
        fprintf(stderr, "Cannot bind/listen on port %u\n", (unsigned)port);
        CLOSE_SOCKET(listener); network_done(); return 1;
    }
    printf("Le Quang Loi - 20235767 | HW6 Bai 1 threaded server | port %u\n",
           (unsigned)port);
    fflush(stdout);
    for (;;) {
        Job *job;
        peer = accept(listener, NULL, NULL);
        if (peer == INVALID_SOCKET) continue;
        job = (Job *)malloc(sizeof(*job));
        if (!job) { CLOSE_SOCKET(peer); continue; }
        job->socket_fd = peer;
        job->serial = ++serial;
        job->start_time = start_time;
#ifdef _WIN32
        {
            uintptr_t thread_id = _beginthreadex(NULL, 0, worker, job, 0, NULL);
            if (!thread_id) { CLOSE_SOCKET(peer); free(job); }
            else CloseHandle((HANDLE)thread_id);
        }
#else
        {
            pthread_t thread_id;
            if (pthread_create(&thread_id, NULL, worker, job) != 0) {
                CLOSE_SOCKET(peer); free(job);
            } else pthread_detach(thread_id);
        }
#endif
    }
}
