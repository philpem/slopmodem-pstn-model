/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200112L
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "vbt/profile.h"

enum { frame_samples = 160, frame_bytes = 324, payload_bytes = 320 };

static int read_exact(int fd, void *buffer, size_t count)
{
    unsigned char *p = buffer;
    while (count) {
        ssize_t got = read(fd, p, count);
        if (got == 0) return 0;
        if (got < 0) { if (errno == EINTR) continue; return -1; }
        p += got; count -= (size_t)got;
    }
    return 1;
}

static int write_exact(int fd, const void *buffer, size_t count)
{
    const unsigned char *p = buffer;
    while (count) {
        ssize_t put = write(fd, p, count);
        if (put < 0) { if (errno == EINTR) continue; return -1; }
        p += put; count -= (size_t)put;
    }
    return 0;
}

static int peer_socket(const char *role, int port)
{
    struct sockaddr_in address;
    int fd;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons((uint16_t)port);
    if (!strcmp(role, "server")) {
        int listener = socket(AF_INET, SOCK_STREAM, 0);
        int one = 1;
        if (listener < 0) return -1;
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (bind(listener, (struct sockaddr *)&address, sizeof(address)) || listen(listener, 1)) return -1;
        fd = accept(listener, NULL, NULL); close(listener);
        if (fd >= 0) setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        return fd;
    }
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    for (int i = 0; i < 200; ++i) {
        if (!connect(fd, (struct sockaddr *)&address, sizeof(address))) {
            int one = 1;
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
            return fd;
        }
        { struct timespec retry = { 0, 50000000L }; nanosleep(&retry, NULL); }
    }
    close(fd); return -1;
}

int main(int argc, char **argv)
{
    const char *name = getenv("VBT_PROFILE");
    const char *role = getenv("CHAN_ROLE");
    const struct vbt_profile *profile;
    struct vbt_path path;
    int audio_fd, peer, port;
    unsigned char frame[frame_bytes];
    unsigned char received[payload_bytes];
    (void)argc;
    if (!name || !(profile = vbt_profile_find(name))) {
        fprintf(stderr, "vbt-chanshim: VBT_PROFILE must name a shared profile\n"); return 2;
    }
    if (!role) role = "client";
    port = getenv("CHAN_PORT") ? atoi(getenv("CHAN_PORT")) : 45001;
    if (argc < 3 || (audio_fd = atoi(argv[argc - 2])) < 0 || (peer = peer_socket(role, port)) < 0) return 2;
    vbt_path_init(&path, profile, 8000);
    fprintf(stderr, "vbt-chanshim: role=%s profile=%s\n", role, profile->name);
    while (read_exact(audio_fd, frame, sizeof(frame)) > 0) {
        int32_t type;
        memcpy(&type, frame, sizeof(type));
        if (type != 0) continue;
        vbt_path_process(&path, (int16_t *)(frame + 4), frame_samples);
        if (write_exact(peer, frame + 4, payload_bytes) || read_exact(peer, received, payload_bytes) <= 0) break;
        memset(frame, 0, sizeof(frame));
        memcpy(frame, &type, sizeof(type)); memcpy(frame + 4, received, payload_bytes);
        if (write_exact(audio_fd, frame, sizeof(frame))) break;
    }
    close(peer); return 0;
}
