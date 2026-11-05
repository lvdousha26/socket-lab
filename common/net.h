#ifndef SOCKET_LAB_NET_H
#define SOCKET_LAB_NET_H

/* The lab is written against POSIX sockets. This header only exists so the
   same sources also compile with MinGW-w64; it does not try to hide how
   sockets work. Every platform difference in the project lives here. */

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
typedef SOCKET socket_t;
#  define NET_BAD_SOCKET INVALID_SOCKET
#else
#  include <sys/types.h>
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <netinet/tcp.h>
#  include <arpa/inet.h>
#  include <netdb.h>
#  include <unistd.h>
#  include <errno.h>
#  include <fcntl.h>
typedef int socket_t;
#  define NET_BAD_SOCKET (-1)
#endif

#include <stddef.h>

/* Winsock needs WSAStartup before the first socket call. On POSIX the same
   hook ignores SIGPIPE, which otherwise kills a server the moment it writes
   to a client that has already disconnected. */
int net_init(void);
void net_cleanup(void);
int net_close(socket_t fd);
void net_sleep_ms(int ms);

int net_last_error(void);
int net_retryable(int err);
void net_strerror(int err, char *buf, size_t len);

/* host == NULL binds INADDR_ANY. port == 0 lets the kernel pick a free port;
   the chosen port is written back through bound_port. */
socket_t net_listen(const char *host, unsigned short port, int backlog,
                    unsigned short *bound_port);
socket_t net_connect(const char *host, unsigned short port);
int net_set_nonblocking(socket_t fd, int on);
int net_set_recv_timeout(socket_t fd, int ms);
int net_enable_reuseaddr(socket_t fd);

#endif
