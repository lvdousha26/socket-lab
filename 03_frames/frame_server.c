/* Step 03: length-prefixed frames on top of the byte stream. One detached
   thread per client so the framing code stays easy to read. */

#include "opts.h"
#include "frame.h"
#include "io.h"

#include <pthread.h>
#include <stdlib.h>

struct job {
    socket_t fd;
};

static void *worker(void *arg)
{
    struct job *job = (struct job *)arg;
    socket_t fd = job->fd;
    free(job);

    unsigned char *buf = (unsigned char *)malloc(FRAME_MAX_LEN);
    if (buf == NULL) { net_close(fd); return NULL; }

    for (;;) {
        uint32_t len = 0;
        int rc = frame_recv(fd, buf, FRAME_MAX_LEN, &len, -1);
        if (rc == FRAME_EOF) break;
        if (rc != FRAME_OK) {
            fprintf(stderr, "frame_recv: rc=%d\n", rc);
            break;
        }
        if (frame_send(fd, buf, len) != FRAME_OK) break;
    }

    free(buf);
    net_close(fd);
    return NULL;
}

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
    printf("PORT=%u\n", (unsigned)bound);
    fflush(stdout);

    for (;;) {
        socket_t cfd = accept(lfd, NULL, NULL);
        if (cfd == NET_BAD_SOCKET) {
            if (net_retryable(net_last_error())) continue;
            break;
        }
        struct job *job = (struct job *)malloc(sizeof *job);
        if (job == NULL) { net_close(cfd); continue; }
        job->fd = cfd;

        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        pthread_t tid;
        if (pthread_create(&tid, &attr, worker, job) != 0) {
            free(job);
            net_close(cfd);
        }
        pthread_attr_destroy(&attr);
    }

    net_close(lfd);
    net_cleanup();
    return 0;
}
