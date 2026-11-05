# socket-lab

C programs for working through Unix socket programming, roughly in the order I
ran into the problems. Each step starts with the version that looks correct and
then says what it gets wrong.

```
make          # builds everything into bin/
make check    # unit tests, end-to-end tests, then a 20-client stress run
```

Linux, macOS or WSL; no dependencies beyond a C11 compiler and pthreads. The
same sources also build with MinGW-w64 through the shim in `common/net.h`, but
Windows has no `fork()`, so that one example is POSIX only.

## Run it

```
./bin/echo_server -p 9000           # terminal 1
./bin/echo_client -p 9000 -m hi     # terminal 2
```

Every server takes `-a <addr> -p <port> -b <backlog>`. `-p 0` asks the OS for a
free port and prints `PORT=<n>` as its first line, which is how the test scripts
find the server. Clients take `-a -p -m <message> -n <count> -d <delay_ms>
-s <payload_size> -B`.

## 01 - one client at a time

`01_echo/echo_server.c` is socket, bind, listen, accept, recv, send. Nothing
clever. Two things are already wrong:

- While one client is connected, `accept()` is never called again. Start a
  second `echo_client` and it waits in the listen queue until the first leaves.
- `recv()` returns whatever bytes have arrived, not one message. The loop in
  `common/io.c` sends back exactly what it read, which is fine for a raw echo
  but gives the client no way to tell two replies apart.

`common/io.c` does provide `io_send_all()` and `io_recv_all()`, because `send()`
and `recv()` are allowed to move fewer bytes than asked and do so routinely.

## 02 - three ways to serve more than one client

| file | model | what to watch |
| --- | --- | --- |
| `02_concurrent/fork_server.c` | one process per connection | `SIGCHLD` with `waitpid(..., WNOHANG)` in a loop; the parent must close its copy of the connected fd; `accept()` coming back with `EINTR` |
| `02_concurrent/thread_server.c` | one detached thread per connection | the per-client argument must be heap-allocated, not `&cfd` from the loop; detached threads, otherwise each finished thread holds its resources until process exit |
| `02_concurrent/select_server.c` | one thread, `select()` | rebuild `fd_set` on every iteration since `select()` mutates it; `FD_SETSIZE` is a hard ceiling (1024 on Linux, 64 on Winsock) |

The `select()` server still writes replies with a blocking `io_send_all()`. That
is a simplification: one slow reader can stall the entire loop. A real event
loop keeps an output buffer per client and watches `writefds` too. It is called
out in the code where it happens.

## 03 - frames

`common/frame.h` defines the wire format: a 4-byte big-endian length followed by
the payload, capped at 1 MiB. `common/frame.c` has `frame_send()` and
`frame_recv()`.

```
./bin/frame_server -p 9001
./bin/frame_client -p 9001 -n 8 -B          # send all 8 frames before reading any reply
./bin/frame_client -p 9001 -s 32000 -n 2   # payload larger than one recv()
```

`-B` is the case that breaks step 01: several frames can land in a single
segment. The receiver reads the header first, checks the length against both
`FRAME_MAX_LEN` and the caller's buffer size, then loops until the payload is
complete. Plenty of code feeds a length from the wire straight into an
allocation; here it is validated before anything is read.

Two more simplifications, both noted in the source:

- Header and payload are two separate `send()` calls. `writev()` or a small
  output buffer would avoid the Nagle / delayed-ACK interaction.
- `frame_recv()` waits for the header with `select()`, then reads the payload
  with a blocking loop. If a peer can stop halfway through a frame, set
  `SO_RCVTIMEO` via `net_set_recv_timeout()`.

Not covered: TLS, HTTP, epoll/kqueue, and any event library. This is about what
happens below those layers.

## Tests

`tests/test_frame.c` checks header byte order, binary and empty payloads, a
32 KB frame, coalesced writes, a forged oversized length, EOF and timeout.
`tests/smoke.sh` runs each server against `echo_client`, then checks burst and
large frames against `frame_server`. `tests/stress.sh` puts 20 clients on the
thread and select servers at once. CI runs `make check` on Ubuntu and macOS.

## Layout

```
01_echo/        one connection, no framing
02_concurrent/  fork / thread / select
03_frames/      length-prefixed echo
common/         net (platform shim), io (short reads/writes), frame, cli parsing
tests/          unit test, smoke, stress
```
