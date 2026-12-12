#ifndef HW8_RESOLVER_H
#define HW8_RESOLVER_H
#include "../common.h"
#include <netdb.h>
#include <stdarg.h>

#define QUERY_LIMIT 253
#define RESPONSE_LIMIT 8192

static inline int append_text(char *out, size_t capacity, size_t *used,
                       const char *format, ...) {
    va_list args;
    int count;
    if (*used >= capacity) return 0;
    va_start(args, format);
    count = vsnprintf(out + *used, capacity - *used, format, args);
    va_end(args);
    if (count < 0 || (size_t)count >= capacity - *used) return 0;
    *used += (size_t)count;
    return 1;
}
static inline int numeric_ip_candidate(const char *text) {
    const char *p = text;
    if (!*p) return 0;
    for (; *p; ++p) if ((*p < '0' || *p > '9') && *p != '.') return 0;
    return 1;
}
static inline int valid_domain(const char *text) {
    size_t length = strlen(text), label = 0, i;
    if (!length || length > QUERY_LIMIT) return 0;
    if (text[length - 1] == '.') --length;
    if (!length) return 0;
    for (i = 0; i < length; ++i) {
        unsigned char c = (unsigned char)text[i];
        if (c == '.') {
            if (!label || text[i - 1] == '-') return 0;
            label = 0;
        } else {
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '-')) return 0;
            if ((!label && c == '-') || ++label > 63) return 0;
        }
    }
    return label > 0 && text[length - 1] != '-';
}
static inline void resolve_domain(const char *query, char *out, size_t capacity) {
    struct addrinfo hints, *list = NULL, *item;
    struct in_addr addresses[128];
    size_t used = 0, count = 0, i;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(query, NULL, &hints, &list) != 0) {
        snprintf(out, capacity, "Not found information"); return;
    }
    for (item = list; item; item = item->ai_next) {
        struct in_addr address = ((struct sockaddr_in *)item->ai_addr)->sin_addr;
        char text[INET_ADDRSTRLEN];
        for (i = 0; i < count; ++i)
            if (addresses[i].s_addr == address.s_addr) break;
        if (i < count || count == 128) continue;
        if (!inet_ntop(AF_INET, &address, text, sizeof(text))) continue;
        if (!count) {
            if (!append_text(out, capacity, &used, "Official IP: %s", text)) break;
        } else {
            if (count == 1 && !append_text(out, capacity, &used, "\nAlias IP:")) break;
            if (!append_text(out, capacity, &used, "\n%s", text)) break;
        }
        addresses[count++] = address;
    }
    freeaddrinfo(list);
    if (!count) snprintf(out, capacity, "Not found information");
}
static inline void resolve_ip(const char *query, const struct in_addr *ip,
                       char *out, size_t capacity) {
    struct sockaddr_in address;
    char hostname[1025];
    struct hostent *host;
    size_t used = 0;
    int i;
    (void)query;
    memset(&address, 0, sizeof(address)); address.sin_family = AF_INET;
    address.sin_addr = *ip;
    if (getnameinfo((struct sockaddr *)&address, sizeof(address), hostname,
                    sizeof(hostname), NULL, 0, NI_NAMEREQD) != 0) {
        snprintf(out, capacity, "Not found information"); return;
    }
    append_text(out, capacity, &used, "Official name: %s", hostname);
    /* hostent may expose PTR aliases on some resolvers; absence is normal. */
    host = gethostbyaddr(ip, sizeof(*ip), AF_INET);
    if (host && host->h_aliases) {
        int header = 0;
        for (i = 0; host->h_aliases[i]; ++i) {
            int j, duplicate = strcmp(host->h_aliases[i], hostname) == 0;
            for (j = 0; j < i; ++j)
                if (strcmp(host->h_aliases[i], host->h_aliases[j]) == 0) duplicate = 1;
            if (duplicate) continue;
            if (!header) {
                if (!append_text(out, capacity, &used, "\nAlias name:")) break;
                header = 1;
            }
            if (!append_text(out, capacity, &used, "\n%s", host->h_aliases[i])) break;
        }
    }
}
static inline void resolve_query(const char *query, char *out, size_t capacity) {
    struct in_addr ip;
    if (numeric_ip_candidate(query)) {
        if (inet_pton(AF_INET, query, &ip) != 1)
            snprintf(out, capacity, "IP Address is invalid");
        else resolve_ip(query, &ip, out, capacity);
    } else if (!valid_domain(query)) {
        snprintf(out, capacity, "Not found information");
    } else resolve_domain(query, out, capacity);
}
#endif
