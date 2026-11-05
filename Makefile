CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
INCS     = -Icommon

ifeq ($(OS),Windows_NT)
  LIBS = -lws2_32 -lpthread
  EXE  = .exe
else
  LIBS = -lpthread
  EXE  =
endif

COMMON = common/net.c common/io.c common/frame.c

BINS = echo_server echo_client fork_server thread_server select_server \
       frame_server frame_client test_frame

.PHONY: all check clean
all: $(addprefix bin/,$(addsuffix $(EXE),$(BINS)))

bin:
	mkdir -p bin

bin/echo_server$(EXE): 01_echo/echo_server.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ 01_echo/echo_server.c $(COMMON) $(LIBS)

bin/echo_client$(EXE): 01_echo/echo_client.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ 01_echo/echo_client.c $(COMMON) $(LIBS)

bin/fork_server$(EXE): 02_concurrent/fork_server.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ 02_concurrent/fork_server.c $(COMMON) $(LIBS)

bin/thread_server$(EXE): 02_concurrent/thread_server.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ 02_concurrent/thread_server.c $(COMMON) $(LIBS)

bin/select_server$(EXE): 02_concurrent/select_server.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ 02_concurrent/select_server.c $(COMMON) $(LIBS)

bin/frame_server$(EXE): 03_frames/frame_server.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ 03_frames/frame_server.c $(COMMON) $(LIBS)

bin/frame_client$(EXE): 03_frames/frame_client.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ 03_frames/frame_client.c $(COMMON) $(LIBS)

bin/test_frame$(EXE): tests/test_frame.c $(COMMON) | bin
	$(CC) $(CFLAGS) $(INCS) -o $@ tests/test_frame.c $(COMMON) $(LIBS)

check: all
	./bin/test_frame$(EXE)
	bash tests/smoke.sh
	bash tests/stress.sh

clean:
	rm -rf bin
