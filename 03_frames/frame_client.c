/* Checks that the framed echo survives split reads and coalesced writes.
   -B sends all -n frames before reading any reply, which is the case that
   breaks a naive read()-once-per-message server. */

#include "opts.h"
#include "frame.h"
#include "io.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void make_payload(unsigned char *buf, uint32_t size, int index,
                         const char *message)
{
    if (size >= 9) {
        /* An index in the first bytes lets us detect reordered replies. */
        snprintf((char *)buf, 9, "%08x", (unsigned)index);
        for (uint32_t i = 8; i < size; i++)
            buf[i] = (unsigned char)('a' + ((i + (uint32_t)index) % 26));
    } else {
        size_t mlen = strlen(message);
        for (uint32_t i = 0; i < size; i++)
            buf[i] = mlen ? (unsigned char)message[i % mlen] : (unsigned char)'x';
    }
}

int main(int argc, char **argv)
{
    struct client_opts o;
    if (parse_client_args(argc, argv, &o) != 0) return 2;

    uint32_t size = o.payload_size ? o.payload_size : (uint32_t)strlen(o.message);
    if (size == 0) size = 1;
    if (size > FRAME_MAX_LEN) {
        fprintf(stderr, "payload size must be <= %u\n", (unsigned)FRAME_MAX_LEN);
        return 2;
    }

    unsigned char *out = (unsigned char *)malloc(size);
    unsigned char *in = (unsigned char *)malloc(size);
    if (out == NULL || in == NULL) { free(out); free(in); return 1; }

    if (net_init() != 0) { free(out); free(in); return 1; }
    socket_t fd = net_connect(o.addr, o.port);
    if (fd == NET_BAD_SOCKET) {
        char msg[256];
        net_strerror(net_last_error(), msg, sizeof msg);
        fprintf(stderr, "connect: %s\n", msg);
        free(out); free(in);
        return 1;
    }

    int failed = 0;
    if (o.burst) {
        for (int i = 0; i < o.count; i++) {
            make_payload(out, size, i, o.message);
            if (frame_send(fd, out, size) != FRAME_OK) { failed = 1; break; }
        }
    }

    for (int i = 0; i < o.count && !failed; i++) {
        make_payload(out, size, i, o.message);
        if (!o.burst && frame_send(fd, out, size) != FRAME_OK) { failed = 1; break; }

        uint32_t got = 0;
        memset(in, 0, size);
        if (frame_recv(fd, in, size, &got, 5000) != FRAME_OK ||
            got != size || memcmp(in, out, size) != 0) {
            fprintf(stderr, "frame %d mismatch (got %u of %u bytes)\n",
                    i, (unsigned)got, (unsigned)size);
            failed = 1;
            break;
        }
        if (o.delay_ms > 0) net_sleep_ms(o.delay_ms);
    }

    net_close(fd);
    net_cleanup();
    free(out);
    free(in);
    if (failed) return 1;
    printf("frames ok: %d x %u bytes%s\n", o.count, (unsigned)size,
           o.burst ? " (burst)" : "");
    return 0;
}
