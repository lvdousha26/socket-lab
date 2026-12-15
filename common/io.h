#ifndef SOCKET_LAB_IO_H
#define SOCKET_LAB_IO_H

#include "net.h"

/* send()/recv() move fewer bytes than asked, all the time. These wrappers
   loop. Return values: 0 = done, 1 = peer closed before any data (recv
   only), -1 = error (including a partial read followed by EOF). */
int io_send_all(socket_t fd, const void *buf, size_t len);
int io_recv_all(socket_t fd, void *buf, size_t len);
int io_recv_some(socket_t fd, void *buf, size_t len, size_t *got);

/* The deliberately naive echo loop used by steps 01 and 02: one recv() is
   treated as one message. Step 03 replaces it with real framing. */
int io_echo_loop(socket_t fd);

#endif
