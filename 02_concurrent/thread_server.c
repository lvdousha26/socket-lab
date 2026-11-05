/* Step 02b: one detached thread per connection. Cheaper than fork, and the
   price is that every connection now shares the same address space. */

#include "opts.h"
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
    io_echo_loop(fd);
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

        /* Heap-allocated on purpose: passing &cfd would hand the thread the
           address of a variable that the next loop iteration overwrites. */
        struct job *job = (struct job *)malloc(sizeof *job);
        if (job == NULL) { net_close(cfd); continue; }
        job->fd = cfd;

        pthread_attr_t attr;
        pthread_attr_init(&attr);
        /* Without detach (or a join), every finished thread keeps its stack
           and thread id around until process exit. */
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
