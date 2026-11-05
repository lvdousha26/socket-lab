/* Step 02c: one thread, many clients, driven by select(). No per-connection
   stack, but fd_set has a fixed size and must be rebuilt on every iteration. */

#include "opts.h"
#include "io.h"

#ifndef _WIN32
#  include <sys/select.h>
#endif

static socket_t clients[FD_SETSIZE];

int main(int argc, char **argv)
{
    struct server_opts o;
    if (parse_server_args(argc, argv, &o) != 0) return 2;
    if (net_init() != 0) return 1;
    for (int i = 0; i < FD_SETSIZE; i++) clients[i] = NET_BAD_SOCKET;

    unsigned short bound = o.port;
    socket_t lfd = net_listen(o.addr, o.port, o.backlog, &bound);
    if (lfd == NET_BAD_SOCKET) {
        char msg[256];
        net_strerror(net_last_error(), msg, sizeof msg);
        fprintf(stderr, "listen: %s\n", msg);
        return 1;
    }
    printf("PORT=%u\n", (unsigned)bound);
    fflush(stdout);

    for (;;) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(lfd, &rfds);
        socket_t maxfd = lfd;
        for (int i = 0; i < FD_SETSIZE; i++) {
            if (clients[i] == NET_BAD_SOCKET) continue;
            FD_SET(clients[i], &rfds);
            if (clients[i] > maxfd) maxfd = clients[i];
        }

        /* select() mutates rfds, which is why the set is rebuilt each round.
           Windows ignores the first argument; POSIX needs maxfd + 1. */
        int ready = select((int)(maxfd + 1), &rfds, NULL, NULL, NULL);
        if (ready < 0) {
            if (net_retryable(net_last_error())) continue;
            break;
        }

        if (FD_ISSET(lfd, &rfds)) {
            socket_t cfd = accept(lfd, NULL, NULL);
            if (cfd != NET_BAD_SOCKET) {
                int slot = -1;
                for (int i = 0; i < FD_SETSIZE; i++) {
                    if (clients[i] == NET_BAD_SOCKET) { slot = i; break; }
                }
                if (slot < 0) net_close(cfd);   /* FD_SETSIZE is a hard wall */
                else clients[slot] = cfd;
            }
        }

        for (int i = 0; i < FD_SETSIZE; i++) {
            socket_t fd = clients[i];
            if (fd == NET_BAD_SOCKET || !FD_ISSET(fd, &rfds)) continue;
            char buf[4096];
            size_t got = 0;
            int rc = io_recv_some(fd, buf, sizeof buf, &got);
            if (rc != 0 || got == 0 ||
                io_send_all(fd, buf, got) != 0) {
                net_close(fd);
                clients[i] = NET_BAD_SOCKET;
            }
        }
        /* Blocking send_all() above is a simplification: a slow reader can
           stall the whole loop. A production loop keeps a per-client output
           buffer and watches writefds too. */
    }

    net_close(lfd);
    net_cleanup();
    return 0;
}
