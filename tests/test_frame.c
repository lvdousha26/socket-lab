/* Unit tests for the framing layer, plus a few checks that need a real
   (loopback) TCP connection. */

#include "frame.h"
#include "io.h"
#include "net.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond) do {                                                    \
    if (!(cond)) {                                                          \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        failures++;                                                         \
    }                                                                       \
} while (0)

static int make_pair(socket_t *client, socket_t *server)
{
    unsigned short port = 0;
    socket_t lfd = net_listen("127.0.0.1", 0, 4, &port);
    if (lfd == NET_BAD_SOCKET) return -1;
    socket_t c = net_connect("127.0.0.1", port);
    if (c == NET_BAD_SOCKET) { net_close(lfd); return -1; }
    socket_t s = accept(lfd, NULL, NULL);
    net_close(lfd);
    if (s == NET_BAD_SOCKET) { net_close(c); return -1; }
    *client = c;
    *server = s;
    return 0;
}

static void test_header(void)
{
    const uint32_t values[] = {0, 1, 255, 256, 65535, 65536, FRAME_MAX_LEN};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        unsigned char h[FRAME_HEADER_LEN];
        frame_encode(values[i], h);
        CHECK(frame_decode(h) == values[i]);
    }
    unsigned char h[FRAME_HEADER_LEN];
    frame_encode(0x01020304u, h);
    CHECK(h[0] == 1 && h[1] == 2 && h[2] == 3 && h[3] == 4);
}

static void test_roundtrip(void)
{
    socket_t c, s;
    if (make_pair(&c, &s) != 0) { CHECK(0); return; }

    unsigned char *buf = (unsigned char *)malloc(65536);
    if (buf == NULL) { CHECK(0); net_close(c); net_close(s); return; }

    const char *text = "hello";
    uint32_t got = 0;
    CHECK(frame_send(c, text, (uint32_t)strlen(text)) == FRAME_OK);
    CHECK(frame_recv(s, buf, 65536, &got, 2000) == FRAME_OK);
    CHECK(got == strlen(text) && memcmp(buf, text, got) == 0);

    /* A payload with embedded NUL bytes must survive unchanged. */
    const unsigned char binary[] = {0x00, 0x01, 0xff, 0x00, 0x7f};
    CHECK(frame_send(c, binary, sizeof binary) == FRAME_OK);
    CHECK(frame_recv(s, buf, 65536, &got, 2000) == FRAME_OK);
    CHECK(got == sizeof binary && memcmp(buf, binary, got) == 0);

    /* Empty frame: header only. */
    CHECK(frame_send(c, NULL, 0) == FRAME_OK);
    CHECK(frame_recv(s, buf, 65536, &got, 2000) == FRAME_OK);
    CHECK(got == 0);

    /* Larger than one recv(); exercises the loop inside io_recv_all(). */
    uint32_t big = 32000;
    for (uint32_t i = 0; i < big; i++) buf[i] = (unsigned char)(i % 251);
    CHECK(frame_send(c, buf, big) == FRAME_OK);
    unsigned char *in = (unsigned char *)malloc(big);
    if (in != NULL) {
        CHECK(frame_recv(s, in, big, &got, 2000) == FRAME_OK);
        CHECK(got == big && memcmp(in, buf, big) == 0);
        free(in);
    } else CHECK(0);

    free(buf);
    net_close(c);
    net_close(s);
}

static void test_burst(void)
{
    socket_t c, s;
    if (make_pair(&c, &s) != 0) { CHECK(0); return; }

    const char *msgs[] = {"one", "two", "three"};
    for (int i = 0; i < 3; i++)
        CHECK(frame_send(c, msgs[i], (uint32_t)strlen(msgs[i])) == FRAME_OK);

    unsigned char buf[64];
    for (int i = 0; i < 3; i++) {
        uint32_t got = 0;
        CHECK(frame_recv(s, buf, sizeof buf, &got, 2000) == FRAME_OK);
        CHECK(got == strlen(msgs[i]));
        CHECK(memcmp(buf, msgs[i], got) == 0);
    }
    net_close(c);
    net_close(s);
}

static void test_bad_length(void)
{
    socket_t c, s;
    if (make_pair(&c, &s) != 0) { CHECK(0); return; }

    unsigned char header[FRAME_HEADER_LEN];
    frame_encode(FRAME_MAX_LEN + 1, header);
    CHECK(io_send_all(c, header, sizeof header) == 0);
    unsigned char buf[16];
    uint32_t got = 0;
    CHECK(frame_recv(s, buf, sizeof buf, &got, 2000) == FRAME_TOO_LARGE);
    CHECK(frame_send(c, "x", 1) == FRAME_OK);   /* still usable afterwards */
    net_close(c);
    net_close(s);
}

static void test_eof_and_timeout(void)
{
    unsigned char buf[16];
    uint32_t got = 0;
    socket_t c, s;

    if (make_pair(&c, &s) == 0) {
        net_close(c);
        CHECK(frame_recv(s, buf, sizeof buf, &got, 2000) == FRAME_EOF);
        net_close(s);
    } else CHECK(0);

    if (make_pair(&c, &s) == 0) {
        unsigned char header[FRAME_HEADER_LEN];
        frame_encode(1, header);
        CHECK(io_send_all(c, header, sizeof header - 1) == 0);
        net_close(c);
        CHECK(frame_recv(s, buf, sizeof buf, &got, 2000) == FRAME_ERR);
        net_close(s);
    } else CHECK(0);

    if (make_pair(&c, &s) == 0) {
        CHECK(frame_recv(s, buf, sizeof buf, &got, 100) == FRAME_TIMEOUT);
        net_close(c);
        net_close(s);
    } else CHECK(0);
}

int main(void)
{
    if (net_init() != 0) return 1;
    test_header();
    test_roundtrip();
    test_burst();
    test_bad_length();
    test_eof_and_timeout();
    net_cleanup();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("frame tests ok");
    return 0;
}
