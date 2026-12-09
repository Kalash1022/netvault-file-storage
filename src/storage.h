#ifndef NETVAULT_STORAGE_H
#define NETVAULT_STORAGE_H
#include "protocol.h"
#include <pthread.h>
#include <sqlite3.h>
#include <sys/types.h>

typedef struct {
    sqlite3 *db;
    int users_fd, temp_fd, lock_fd;
    pthread_mutex_t auth_lock, fs_lock;
} Vault;
int vault_init(Vault *vault,const char *directory);
void vault_close(Vault *vault);
int vault_register(Vault *vault,const char *name,const char *password);
int vault_login(Vault *vault,const char *name,const char *password,long long *id);
int vault_user_root(Vault *vault,long long id);
int vault_normalize(const char *input,char out[NV_PATH]);
int vault_directory(int root,const char *relative);
int vault_parent(int root,const char *relative,char leaf[256]);
int vault_list(int root,const char *relative,Json *json);
int vault_error(void);
#endif
