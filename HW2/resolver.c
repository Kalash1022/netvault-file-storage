/*
 * IT4062 - Bai tap tuan 2: DNS resolver
 * Sinh vien: Le Quang Loi - MSSV: 20235767
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#endif

/*
 * Kiem tra IPv4 dang a.b.c.d. Ham khong chap nhan dia chi thieu octet,
 * thua ky tu, octet rong hoac octet nam ngoai khoang 0..255.
 */
static int parse_ipv4(const char *text, struct in_addr *address)
{
    unsigned char bytes[4];
    int part;
    const char *p = text;

    for (part = 0; part < 4; ++part) {
        unsigned int value = 0;
        int digit_count = 0;

        while (*p >= '0' && *p <= '9') {
            value = value * 10U + (unsigned int)(*p - '0');
            ++digit_count;
            if (digit_count > 3 || value > 255U)
                return 0;
            ++p;
        }

        if (digit_count == 0)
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

/*
 * Ngan cac dang dia chi rut gon nhu "1.2.3" bi thu vien he thong hieu
 * thanh mot IPv4 khac. De bai yeu cau cac chuoi nay phai khong tim thay.
 */
static int contains_only_digits_and_dots(const char *text)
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

static int same_address(char **addresses, int current_index, int length)
{
    int index;

    for (index = 0; index < current_index; ++index) {
        if (memcmp(addresses[index], addresses[current_index],
                   (size_t)length) == 0)
            return 1;
    }
    return 0;
}

static const char *ipv4_to_text(const char *bytes)
{
    struct in_addr address;

    memcpy(&address.s_addr, bytes, sizeof(address.s_addr));
    return inet_ntoa(address);
}

/* Tra cuu xuoi: ten mien -> danh sach dia chi IPv4. */
static int resolve_domain(const char *domain)
{
    struct hostent *host = gethostbyname(domain);
    int index;
    int alias_header_printed = 0;

    if (host == NULL || host->h_addrtype != AF_INET ||
        host->h_length != (int)sizeof(struct in_addr) ||
        host->h_addr_list == NULL || host->h_addr_list[0] == NULL)
        return 0;

    printf("Official IP: %s\n", ipv4_to_text(host->h_addr_list[0]));

    for (index = 1; host->h_addr_list[index] != NULL; ++index) {
        if (same_address(host->h_addr_list, index, host->h_length))
            continue;
        if (!alias_header_printed) {
            puts("Alias IP:");
            alias_header_printed = 1;
        }
        printf("%s\n", ipv4_to_text(host->h_addr_list[index]));
    }

    return 1;
}

/* Tra cuu nguoc: dia chi IPv4 -> ten mien chinh va cac bi danh. */
static int resolve_ip(const struct in_addr *address)
{
    struct hostent *host = gethostbyaddr((const char *)&address->s_addr,
                                         (int)sizeof(address->s_addr),
                                         AF_INET);
    int index;

    if (host == NULL || host->h_name == NULL || host->h_name[0] == '\0')
        return 0;

    printf("Official name: %s\n", host->h_name);

    if (host->h_aliases != NULL) {
        int alias_header_printed = 0;
        for (index = 0; host->h_aliases[index] != NULL; ++index) {
            if (strcmp(host->h_aliases[index], host->h_name) != 0) {
                if (!alias_header_printed) {
                    puts("Alias name:");
                    alias_header_printed = 1;
                }
                printf("%s\n", host->h_aliases[index]);
            }
        }
    }

    return 1;
}

int main(int argc, char *argv[])
{
    struct in_addr address;
    int found;

#ifdef _WIN32
    WSADATA socket_data;
    if (WSAStartup(MAKEWORD(2, 2), &socket_data) != 0) {
        fprintf(stderr, "Cannot initialize network library\n");
        return EXIT_FAILURE;
    }
#endif

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <domain-name-or-IPv4>\n", argv[0]);
#ifdef _WIN32
        WSACleanup();
#endif
        return EXIT_FAILURE;
    }

    if (argv[1][0] == '\0')
        found = 0;
    else if (parse_ipv4(argv[1], &address))
        found = resolve_ip(&address);
    else if (contains_only_digits_and_dots(argv[1]))
        found = 0;
    else
        found = resolve_domain(argv[1]);

    if (!found)
        puts("Not found information");

#ifdef _WIN32
    WSACleanup();
#endif
    return EXIT_SUCCESS;
}
