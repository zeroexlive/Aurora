#include "ipc.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char dir[] = "/tmp/aurora-ipc-test-XXXXXX";
    assert(mkdtemp(dir));
    setenv("AURORA_IPC_RUNTIME", dir, 1);
    char path[108];
    assert(ipc_path(path, sizeof path) == 0);

    int server = ipc_listen(path);
    assert(server >= 0);
    int client = ipc_connect(path);
    assert(client >= 0);
    int peer = accept(server, NULL, NULL);
    assert(peer >= 0);
    assert(ipc_peer_is_self(peer));
    assert(ipc_write(client, "ping\n") == 0);
    char message[64];
    assert(ipc_read(peer, message, sizeof message) == 0);
    assert(!strcmp(message, "ping"));
    /* A live socket must not be reclaimed. */
    assert(ipc_listen(path) < 0 && errno == EADDRINUSE);
    close(client);
    close(peer);
    close(server);

    /* Stale socket from a crashed instance is reclaimed. */
    server = ipc_listen(path);
    assert(server >= 0);
    close(server);

    /* A symlink at the socket path is rejected, not followed. */
    unlink(path);
    char target[256];
    snprintf(target, sizeof target, "%s/target", dir);
    assert(symlink(target, path) == 0);
    assert(ipc_listen(path) < 0 && errno == EPERM);
    struct stat st;
    assert(lstat(target, &st) != 0); /* target never created */

    puts("ipc tests passed");
    return 0;
}
