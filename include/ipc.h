#ifndef AURORA_IPC_H
#define AURORA_IPC_H
#include <stddef.h>
int ipc_path(char *out,size_t cap);
int ipc_listen(const char *path);
int ipc_connect(const char *path);
int ipc_read(int fd,char *out,size_t cap);
int ipc_write(int fd,const char *s);
/* 1 when the connected peer runs as our uid (SO_PEERCRED). */
int ipc_peer_is_self(int fd);
#endif
