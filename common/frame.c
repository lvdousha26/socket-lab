#include "frame.h"
#include "io.h"

#ifndef _WIN32
#  include <sys/select.h>
#  include <sys/time.h>
#endif

void frame_encode(uint32_t len, unsigned char out[FRAME_HEADER_LEN])
{
    out[0] = (unsigned char)(len >> 24);
    out[1] = (unsigned char)(len >> 16);
    out[2] = (unsigned char)(len >> 8);
    out[3] = (unsigned char)len;
}

uint32_t frame_decode(const unsigned char in[FRAME_HEADER_LEN])
{
    return ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) |
           ((uint32_t)in[2] << 8) | (uint32_t)in[3];
}

int frame_send(socket_t fd, const void *payload, uint32_t len)
{
    unsigned char header[FRAME_HEADER_LEN];
    if (len > FRAME_MAX_LEN) return FRAME_TOO_LARGE;
    frame_encode(len, header);

    /* Two send() calls, one byte stream. The peer may see header+payload in
       one recv(), or the header alone, or half the payload. That is exactly
       what frame_recv() has to cope with. */
    if (io_send_all(fd, header, sizeof header) != 0) return FRAME_ERR;
    if (len > 0 && io_send_all(fd, payload, len) != 0) return FRAME_ERR;
    return FRAME_OK;
}

int frame_recv(socket_t fd, void *buf, uint32_t cap, uint32_t *len, int timeout_ms)
{
    unsigned char header[FRAME_HEADER_LEN];
    fd_set rfds;
    struct timeval tv;
    struct timeval *wait = NULL;

    *len = 0;
    if (timeout_ms >= 0) {
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
        wait = &tv;
    }

    FD_ZERO(&rfds);
    FD_SET(fd, &rfds);
    int ready = select((int)(fd + 1), &rfds, NULL, NULL, wait);
    if (ready == 0) return FRAME_TIMEOUT;
    if (ready < 0)
        return net_retryable(net_last_error()) ? FRAME_TIMEOUT : FRAME_ERR;

    int rc = io_recv_all(fd, header, sizeof header);
    if (rc == 1) return FRAME_EOF;
    if (rc < 0) return FRAME_ERR;

    uint32_t n = frame_decode(header);
    /* Never trust a length from the wire before allocating or reading. */
    if (n > FRAME_MAX_LEN || n > cap) return FRAME_TOO_LARGE;
    if (n > 0) {
        rc = io_recv_all(fd, buf, n);
        if (rc != 0) return FRAME_ERR;          /* truncated frame */
    }
    *len = n;
    return FRAME_OK;
}
