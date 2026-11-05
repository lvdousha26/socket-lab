/* Step 02a: one child process per connection. POSIX only. */

#ifndef _WIN32

#include "opts.h"
#include "io.h"

#include <sys/wait.h>
#include <signal.h>

/* SIGCHLD arrives while accept() is blocked. Without a handler, every child
   becomes a zombie until the server exits. The loop matters: several children
   can finish before one signal is delivered, and signals are not queued. */
static void reap_children(int signo)
{
    (void)signo;
    int saved = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0) { }
    errno = saved;
}

int main(int argc, char **argv)
{
    struct server_opts o;
    if (parse_server_args(argc, argv, &o) != 0) return 2;
    if (net_init() != 0) return 1;

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = reap_children;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_NOCLDSTOP;   /* deliberately no SA_RESTART, see below */
    if (sigaction(SIGCHLD, &sa, NULL) != 0) return 1;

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
            /* A child exiting interrupts accept() with EINTR. Restart it. */
            if (net_retryable(net_last_error())) continue;
            break;
        }
        pid_t pid = fork();
        if (pid == 0) {
            net_close(lfd);
            io_echo_loop(cfd);
            net_close(cfd);
            _exit(0);
        }
        /* The parent has no use for its copy of the connected descriptor.
           Forgetting this leaks an fd per client. */
        net_close(cfd);
        if (pid < 0) {
            char msg[256];
            net_strerror(net_last_error(), msg, sizeof msg);
            fprintf(stderr, "fork: %s\n", msg);
        }
    }

    net_close(lfd);
    net_cleanup();
    return 0;
}

#else

#include <stdio.h>

int main(void)
{
    fputs("fork_server needs fork()/waitpid(); run it on Linux, macOS or WSL.\n", stderr);
    return 0;
}

#endif
