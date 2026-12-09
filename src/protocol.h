#ifndef NETVAULT_PROTOCOL_H
#define NETVAULT_PROTOCOL_H
#include <stddef.h>
#include <stdint.h>
#include <openssl/ssl.h>

#define NV_FRAME_LIMIT (1024U * 1024U)
#define NV_CHUNK 65536U
#define NV_PATH 1024
#define NV_NAME 64
#define NV_MAX_FILE (100ULL * 1024 * 1024)
#define NV_RESPONSE 0x8000
enum { NV_HELLO=1, NV_REGISTER, NV_LOGIN, NV_LOGOUT, NV_LIST, NV_MKDIR,
       NV_DELETE, NV_RENAME, NV_PUT, NV_DATA, NV_COMMIT, NV_ABORT, NV_GET, NV_END };
enum { NV_OK=0, NV_BAD_REQUEST=1, NV_UNAUTHORIZED=2, NV_FORBIDDEN=3,
       NV_NOT_FOUND=4, NV_CONFLICT=5, NV_TOO_LARGE=6, NV_IO_ERROR=7,
       NV_INTEGRITY=8, NV_BUSY=9 };
typedef struct { uint16_t op, status; uint64_t length; unsigned char *data; } Frame;
typedef struct { const unsigned char *data; size_t size, offset; } Reader;
typedef struct { char *data; size_t size, capacity; int failed; } Json;
int nv_read(SSL *ssl, void *data, size_t count);
int nv_write(SSL *ssl, const void *data, size_t count);
int nv_receive(SSL *ssl, Frame *frame);
void nv_free_frame(Frame *frame);
int nv_send(SSL *ssl, uint16_t op, uint16_t status, const void *data, size_t count);
int nv_reply(SSL *ssl, uint16_t op, uint16_t status, const char *message);
int nv_string(Reader *reader, char *out, size_t capacity);
int nv_u64(Reader *reader, uint64_t *value);
int nv_bytes(Reader *reader, void *out, size_t length);
int nv_done(Reader *reader);
int nv_utf8(const unsigned char *text, size_t length);
void json_init(Json *json);
void json_add(Json *json, const char *text);
void json_format(Json *json, const char *format, ...);
void json_string(Json *json, const char *text);
void json_free(Json *json);
#endif
