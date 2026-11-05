/* Step 01: the smallest server that still works.
   One process, one accept() loop, one client at a time. */

#include "opts.h"
#include "io.h"

int main(int argc, char **argv)
{
    struct server_opts o;
    if (parse_server_args(argc, argv, &o) != 0) return 2;
    if (net_init() != 0) return 1;

    unsigned short bound = o.port;
    socket_t lfd = net_listen(o.addr, o.port, o.backlog, &bound);
    if (lfd == NET_BAD_SOCKET) {
        char msg[256];
        net_strerror(net_last_error(), msg, sizeof msg);
        fprintf(stderr, "listen: %s\n", msg);
        return 1;
    }
    /* Also the handshake used by tests/smoke.sh to learn the picked port. */
    printf("PORT=%u\n", (unsigned)bound);
    fflush(stdout);

    for (;;) {
        socket_t cfd = accept(lfd, NULL, NULL);
        if (cfd == NET_BAD_SOCKET) {
            if (net_retryable(net_last_error())) continue;
            break;
        }
        /* While this client is connected nobody else gets accepted. Open a
           second client in another terminal and watch it wait. */
        io_echo_loop(cfd);
        net_close(cfd);
    }

    net_close(lfd);
    net_cleanup();
    return 0;
}
