#ifndef SOCKET_LAB_FRAME_H
#define SOCKET_LAB_FRAME_H

#include "net.h"
#include <stdint.h>

/* Wire format: 4-byte big-endian payload length, then the payload. */
#define FRAME_HEADER_LEN 4u
#define FRAME_MAX_LEN    (1u << 20)

enum {
    FRAME_OK = 0,
    FRAME_EOF = 1,
    FRAME_ERR = -1,
    FRAME_TIMEOUT = -2,
    FRAME_TOO_LARGE = -3
};

void frame_encode(uint32_t len, unsigned char out[FRAME_HEADER_LEN]);
uint32_t frame_decode(const unsigned char in[FRAME_HEADER_LEN]);

int frame_send(socket_t fd, const void *payload, uint32_t len);
/* buf must hold at least cap bytes. A negative timeout_ms means "wait forever". */
int frame_recv(socket_t fd, void *buf, uint32_t cap, uint32_t *len, int timeout_ms);

#endif
