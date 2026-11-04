/* IT4062 - HW3 - Bai 1 - UDP client
 * Le Quang Loi - 20235767
 */

#include "common.h"
#include <string.h>

#define MESSAGE_SIZE 4096
#define RESPONSE_SIZE (MESSAGE_SIZE + 2)

static int read_line(char *buffer, size_t size)
{
    size_t length;
    int ch;

    if (fgets(buffer, (int)size, stdin) == NULL)
        return 0;
    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[--length] = '\0';
        if (length > 0 && buffer[length - 1] == '\r')
            buffer[length - 1] = '\0';
        return 1;
    }
    ch = fgetc(stdin);
    if (ch == EOF)
        return 1;
    while (ch != '\n' && ch != EOF)
        ch = fgetc(stdin);
    fprintf(stderr, "Input is too long\n");
    return -1;
}

static int parse_server_ip(const char *text, struct in_addr *address)
{
    unsigned char bytes[4];
    const char *p = text;
    int part;

    for (part = 0; part < 4; ++part) {
        unsigned int value = 0;
        int count = 0;
        while (*p >= '0' && *p <= '9') {
            value = value * 10U + (unsigned int)(*p - '0');
            ++count;
            if (count > 3 || value > 255U)
                return 0;
            ++p;
        }
        if (count == 0)
            return 0;
        bytes[part] = (unsigned char)value;
        if (part < 3) {
            if (*p != '.')
                return 0;
            ++p;
        }
    }
    if (*p != '\0')
        return 0;
    memcpy(&address->s_addr, bytes, sizeof(bytes));
    return 1;
}

static int set_receive_timeout(socket_t socket_fd)
{
#ifdef _WIN32
    DWORD timeout = 5000;
    return setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO,
                      (const char *)&timeout, sizeof(timeout)) != SOCKET_ERROR;
#else
    struct timeval timeout;
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;
    return setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO,
                      &timeout, sizeof(timeout)) != SOCKET_ERROR;
#endif
}

static void print_response(char *response)
{
    char *separator;

    if (strcmp(response, "Error") == 0) {
        puts("Error");
        return;
    }
    separator = strchr(response, '\n');
    if (separator == NULL) {
        puts("Invalid response from server");
        return;
    }
    *separator = '\0';
    if (response[0] != '\0')
        puts(response);
    if (separator[1] != '\0')
        puts(separator + 1);
}

int main(int argc, char *argv[])
{
    socket_t client_socket;
    struct sockaddr_in server_address;
    struct sockaddr_in sender_address;
    socket_length_t sender_length;
    unsigned short port;
    char message[MESSAGE_SIZE];
    char response[RESPONSE_SIZE];
    int read_result;
    int received;

    if (argc != 3 || !parse_port(argv[2], &port)) {
        fprintf(stderr, "Usage: %s <IPAddress> <PortNumber 1-65535>\n", argv[0]);
        return EXIT_FAILURE;
    }
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(port);
    if (!parse_server_ip(argv[1], &server_address.sin_addr)) {
        fprintf(stderr, "Server IP address is invalid\n");
        return EXIT_FAILURE;
    }
    if (!network_initialize())
        return EXIT_FAILURE;

    client_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (client_socket == INVALID_SOCKET) {
        print_socket_error("Cannot create socket");
        network_cleanup();
        return EXIT_FAILURE;
    }
    if (!set_receive_timeout(client_socket)) {
        print_socket_error("Cannot set receive timeout");
        socket_close(client_socket);
        network_cleanup();
        return EXIT_FAILURE;
    }

    puts("Le Quang Loi - 20235767 - UDP string client");
    for (;;) {
        printf("Input string (empty to quit): ");
        fflush(stdout);
        read_result = read_line(message, sizeof(message));
        if (read_result == 0 || message[0] == '\0')
            break;
        if (read_result < 0)
            continue;

        if (sendto(client_socket, message, (int)strlen(message), 0,
                   (struct sockaddr *)&server_address,
                   (socket_length_t)sizeof(server_address)) == SOCKET_ERROR) {
            print_socket_error("Cannot send request");
            continue;
        }

        sender_length = (socket_length_t)sizeof(sender_address);
        received = recvfrom(client_socket, response, RESPONSE_SIZE - 1, 0,
                            (struct sockaddr *)&sender_address, &sender_length);
        if (received == SOCKET_ERROR) {
            print_socket_error("No response from server");
            continue;
        }
        if (sender_address.sin_addr.s_addr != server_address.sin_addr.s_addr ||
            sender_address.sin_port != server_address.sin_port) {
            puts("Ignored response from an unknown endpoint");
            continue;
        }
        response[received] = '\0';
        print_response(response);
    }

    socket_close(client_socket);
    network_cleanup();
    return EXIT_SUCCESS;
}
