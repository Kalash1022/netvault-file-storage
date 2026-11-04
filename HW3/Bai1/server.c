/* IT4062 - HW3 - Bai 1 - UDP server
 * Le Quang Loi - 20235767
 */

#include "common.h"
#include <ctype.h>
#include <string.h>

#define REQUEST_SIZE 4096
#define RESPONSE_SIZE (REQUEST_SIZE + 2)

static int split_string(const char *input, char *digits, char *letters)
{
    size_t digit_index = 0;
    size_t letter_index = 0;
    const unsigned char *p = (const unsigned char *)input;

    while (*p != '\0') {
        if (isdigit(*p))
            digits[digit_index++] = (char)*p;
        else if (isalpha(*p))
            letters[letter_index++] = (char)*p;
        else
            return 0;
        ++p;
    }
    digits[digit_index] = '\0';
    letters[letter_index] = '\0';
    return 1;
}

int main(int argc, char *argv[])
{
    socket_t server_socket;
    struct sockaddr_in server_address;
    struct sockaddr_in client_address;
    socket_length_t client_length;
    unsigned short port;
    char request[REQUEST_SIZE];
    char digits[REQUEST_SIZE];
    char letters[REQUEST_SIZE];
    char response[RESPONSE_SIZE];
    int received;
    int response_length;

    if (argc != 2 || !parse_port(argv[1], &port)) {
        fprintf(stderr, "Usage: %s <PortNumber 1-65535>\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (!network_initialize())
        return EXIT_FAILURE;

    server_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (server_socket == INVALID_SOCKET) {
        print_socket_error("Cannot create socket");
        network_cleanup();
        return EXIT_FAILURE;
    }

    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = htonl(INADDR_ANY);
    server_address.sin_port = htons(port);

    if (bind(server_socket, (struct sockaddr *)&server_address,
             (socket_length_t)sizeof(server_address)) == SOCKET_ERROR) {
        print_socket_error("Cannot bind socket");
        socket_close(server_socket);
        network_cleanup();
        return EXIT_FAILURE;
    }

    printf("Le Quang Loi - 20235767 - UDP string server\n");
    printf("Listening on port %u...\n", (unsigned int)port);
    fflush(stdout);

    for (;;) {
        client_length = (socket_length_t)sizeof(client_address);
        received = recvfrom(server_socket, request, REQUEST_SIZE - 1, 0,
                            (struct sockaddr *)&client_address, &client_length);
        if (received == SOCKET_ERROR) {
            print_socket_error("Cannot receive datagram");
            continue;
        }
        request[received] = '\0';
        printf("Received from %s:%u: %s\n", inet_ntoa(client_address.sin_addr),
               (unsigned int)ntohs(client_address.sin_port), request);

        if (!split_string(request, digits, letters)) {
            strcpy(response, "Error");
        } else {
            response_length = sprintf(response, "%s\n%s", digits, letters);
            if (response_length < 0) {
                fprintf(stderr, "Cannot create response\n");
                continue;
            }
        }

        response_length = (int)strlen(response);
        if (sendto(server_socket, response, response_length, 0,
                   (struct sockaddr *)&client_address, client_length)
            == SOCKET_ERROR) {
            print_socket_error("Cannot send response");
            continue;
        }
        printf("Sent: %s\n", strcmp(response, "Error") == 0
               ? "Error" : "digit string and letter string");
        fflush(stdout);
    }
}
