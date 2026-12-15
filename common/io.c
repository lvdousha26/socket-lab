#include "io.h"

#include <stdio.h>

static int chunk_of(size_t len)
{
    /* Winsock takes an int length, so bound every single call. */
    const size_t cap = 1u << 20;
    return (int)(len > cap ? cap : len);
}

int io_send_all(socket_t fd, const void *buf, size_t len)
{
    const unsigned char *p = (const unsigned char *)buf;
    while (len > 0) {
        /* POSIX: use send() rather than write() so this is the same call on
           both platforms. SIGPIPE is ignored in net_init(). */
        int n = send(fd, (const char *)p, chunk_of(len), 0);
        if (n > 0) {
            p += n;
            len -= (size_t)n;
            continue;
        }
        if (n == 0) return -1;
        if (net_retryable(net_last_error())) continue;
        return -1;
    }
    return 0;
}

int io_recv_some(socket_t fd, void *buf, size_t len, size_t *got)
{
    *got = 0;
    if (len == 0) return 0;
    int n = recv(fd, (char *)buf, chunk_of(len), 0);
    if (n > 0) {
        *got = (size_t)n;
        return 0;
    }
    if (n == 0) return 1;                       /* orderly shutdown */
    if (net_retryable(net_last_error())) return 0;
    return -1;
}

int io_recv_all(socket_t fd, void *buf, size_t len)
{
    unsigned char *p = (unsigned char *)buf;
    while (len > 0) {
        size_t got = 0;
        int rc = io_recv_some(fd, p, len, &got);
        if (rc > 0) return p == buf ? 1 : -1;   /* EOF mid-record is truncation */
        if (rc < 0) return -1;
        if (got == 0) return -1;                /* EAGAIN without a select loop */
        p += got;
        len -= got;
    }
    return 0;
}

int io_echo_loop(socket_t fd)
{
    char buf[4096];
    for (;;) {
        size_t got = 0;
        int rc = io_recv_some(fd, buf, sizeof buf, &got);
        if (rc != 0) break;
        if (got == 0) continue;
        /* No message boundaries here. If a message is split across two TCP
           segments, or two messages arrive in one segment, the reply is
           still byte-for-byte correct -- but the client can no longer tell
           where one response ends and the next begins. */
        if (io_send_all(fd, buf, got) != 0) break;
    }
    return 0;
}
