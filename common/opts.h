#ifndef SOCKET_LAB_OPTS_H
#define SOCKET_LAB_OPTS_H

/* Boring command-line parsing, kept out of the examples. Every server takes
   -a <addr> -p <port> -b <backlog>; every client takes -a -p -m -n -d -s -B. */

#include "net.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct server_opts {
    const char *addr;          /* NULL means bind all interfaces */
    unsigned short port;       /* 0 asks the OS for a free port */
    int backlog;
};

struct client_opts {
    const char *addr;
    unsigned short port;
    const char *message;
    int count;
    int delay_ms;
    int burst;
    uint32_t payload_size;     /* 0 = use -m as the payload */
};

static inline void server_usage(const char *prog)
{
    fprintf(stderr, "usage: %s [-a addr] [-p port] [-b backlog]\n", prog);
}

static inline int parse_server_args(int argc, char **argv, struct server_opts *o)
{
    o->addr = NULL;
    o->port = 9000;
    o->backlog = 16;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 && i + 1 < argc) o->addr = argv[++i];
        else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc)
            o->port = (unsigned short)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "-b") == 0 && i + 1 < argc)
            o->backlog = atoi(argv[++i]);
        else { server_usage(argv[0]); return -1; }
    }
    return 0;
}

static inline void client_usage(const char *prog)
{
    fprintf(stderr,
            "usage: %s [-a addr] [-p port] [-m message] [-n count] [-d delay_ms]\n"
            "       %*s [-s payload_size] [-B]\n",
            prog, (int)strlen(prog), "");
}

static inline int parse_client_args(int argc, char **argv, struct client_opts *o)
{
    o->addr = "127.0.0.1";
    o->port = 9000;
    o->message = "hello";
    o->count = 1;
    o->delay_ms = 0;
    o->burst = 0;
    o->payload_size = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 && i + 1 < argc) o->addr = argv[++i];
        else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc)
            o->port = (unsigned short)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) o->message = argv[++i];
        else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) o->count = atoi(argv[++i]);
        else if (strcmp(argv[i], "-d") == 0 && i + 1 < argc) o->delay_ms = atoi(argv[++i]);
        else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc)
            o->payload_size = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (strcmp(argv[i], "-B") == 0) o->burst = 1;
        else { client_usage(argv[0]); return -1; }
    }
    if (o->count < 1) o->count = 1;
    return 0;
}

#endif
