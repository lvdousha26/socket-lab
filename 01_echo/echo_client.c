/* Sends -n messages one at a time and checks each reply byte for byte. */

#include "opts.h"
#include "io.h"

int main(int argc, char **argv)
{
    struct client_opts o;
    if (parse_client_args(argc, argv, &o) != 0) return 2;
    if (net_init() != 0) return 1;

    socket_t fd = net_connect(o.addr, o.port);
    if (fd == NET_BAD_SOCKET) {
        char msg[256];
        net_strerror(net_last_error(), msg, sizeof msg);
        fprintf(stderr, "connect: %s\n", msg);
        return 1;
    }

    size_t len = strlen(o.message);
    int failed = 0;
    char buf[4096];
    for (int i = 0; i < o.count && !failed; i++) {
        if (io_send_all(fd, o.message, len) != 0) { failed = 1; break; }
        if (io_recv_all(fd, buf, len) != 0) { failed = 1; break; }
        if (memcmp(buf, o.message, len) != 0) { failed = 1; break; }
        if (o.delay_ms > 0) net_sleep_ms(o.delay_ms);
    }

    net_close(fd);
    net_cleanup();
    if (failed) {
        fprintf(stderr, "echo mismatch\n");
        return 1;
    }
    printf("echo ok: %d messages\n", o.count);
    return 0;
}
