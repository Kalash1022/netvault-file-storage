/* IT4062 - HW3 - Bai 2 - UDP DNS server
 * Le Quang Loi - 20235767
 */

#include "common.h"
#ifndef _WIN32
#include <netdb.h>
#endif
#include <stdarg.h>
#include <string.h>

#define QUERY_SIZE 1024
#define RESPONSE_SIZE 8192

static int append_format(char *output, size_t size, size_t *used,
                         const char *format, ...)
{
    va_list arguments;
    int written;

    if (*used >= size)
        return 0;
    va_start(arguments, format);
    written = vsnprintf(output + *used, size - *used, format, arguments);
    va_end(arguments);
    if (written < 0 || (size_t)written >= size - *used)
        return 0;
    *used += (size_t)written;
    return 1;
}

static int parse_ipv4(const char *text, struct in_addr *address)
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

static int looks_like_ip(const char *text)
{
    const char *p = text;

    if (*p == '\0')
        return 0;
    while (*p != '\0') {
        if ((*p < '0' || *p > '9') && *p != '.')
            return 0;
        ++p;
    }
    return 1;
}

static const char *ipv4_to_text(const char *bytes)
{
    struct in_addr address;
    memcpy(&address.s_addr, bytes, sizeof(address.s_addr));
    return inet_ntoa(address);
}

static int duplicate_address(char **addresses, int current, int length)
{
    int index;
    for (index = 0; index < current; ++index) {
        if (memcmp(addresses[index], addresses[current], (size_t)length) == 0)
            return 1;
    }
    return 0;
}

static int resolve_domain(const char *domain, char *output, size_t size)
{
    struct hostent *host = gethostbyname(domain);
    size_t used = 0;
    int index;
    int header_printed = 0;

    if (host == NULL || host->h_addrtype != AF_INET ||
        host->h_length != (int)sizeof(struct in_addr) ||
        host->h_addr_list == NULL || host->h_addr_list[0] == NULL)
        return 0;

    if (!append_format(output, size, &used, "Official IP: %s",
                       ipv4_to_text(host->h_addr_list[0])))
        return -1;
    for (index = 1; host->h_addr_list[index] != NULL; ++index) {
        if (duplicate_address(host->h_addr_list, index, host->h_length))
            continue;
        if (!header_printed) {
            if (!append_format(output, size, &used, "\nAlias IP:"))
                return -1;
            header_printed = 1;
        }
        if (!append_format(output, size, &used, "\n%s",
                           ipv4_to_text(host->h_addr_list[index])))
            return -1;
    }
    return 1;
}

static int resolve_ip(const struct in_addr *address, char *output, size_t size)
{
    struct hostent *host;
    size_t used = 0;
    int index;
    int header_printed = 0;

    host = gethostbyaddr((const char *)&address->s_addr,
                         (int)sizeof(address->s_addr), AF_INET);
    if (host == NULL || host->h_name == NULL || host->h_name[0] == '\0')
        return 0;
    if (!append_format(output, size, &used, "Official name: %s", host->h_name))
        return -1;

    if (host->h_aliases != NULL) {
        for (index = 0; host->h_aliases[index] != NULL; ++index) {
            if (strcmp(host->h_aliases[index], host->h_name) == 0)
                continue;
            if (!header_printed) {
                if (!append_format(output, size, &used, "\nAlias name:"))
                    return -1;
                header_printed = 1;
            }
            if (!append_format(output, size, &used, "\n%s",
                               host->h_aliases[index]))
                return -1;
        }
    }
    return 1;
}

static void resolve_query(const char *query, char *response, size_t size)
{
    struct in_addr address;
    int result;

    if (parse_ipv4(query, &address))
        result = resolve_ip(&address, response, size);
    else if (looks_like_ip(query)) {
        strcpy(response, "IP Address is invalid");
        return;
    } else
        result = resolve_domain(query, response, size);

    if (result == 0)
        strcpy(response, "Not found information");
    else if (result < 0)
        strcpy(response, "Response is too long");
}

int main(int argc, char *argv[])
{
    socket_t server_socket;
    struct sockaddr_in server_address;
    struct sockaddr_in client_address;
    socket_length_t client_length;
    unsigned short port;
    char query[QUERY_SIZE];
    char response[RESPONSE_SIZE];
    int received;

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

    printf("Le Quang Loi - 20235767 - UDP DNS server\n");
    printf("Listening on port %u...\n", (unsigned int)port);
    fflush(stdout);

    for (;;) {
        client_length = (socket_length_t)sizeof(client_address);
        received = recvfrom(server_socket, query, QUERY_SIZE - 1, 0,
                            (struct sockaddr *)&client_address, &client_length);
        if (received == SOCKET_ERROR) {
            print_socket_error("Cannot receive datagram");
            continue;
        }
        query[received] = '\0';
        printf("Received from %s:%u: %s\n", inet_ntoa(client_address.sin_addr),
               (unsigned int)ntohs(client_address.sin_port), query);

        resolve_query(query, response, sizeof(response));
        if (sendto(server_socket, response, (int)strlen(response), 0,
                   (struct sockaddr *)&client_address, client_length)
            == SOCKET_ERROR) {
            print_socket_error("Cannot send response");
            continue;
        }
        printf("Sent: %s\n", response);
        fflush(stdout);
    }
}
