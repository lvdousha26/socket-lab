#!/usr/bin/env bash
# Every server has to answer the plain echo client; the framed server also
# has to handle a burst (coalesced writes) and a payload larger than one recv.

set -u
# shellcheck source=common.sh
. "$(dirname "$0")/common.sh"

fail=0

for srv in echo_server fork_server thread_server select_server; do
    if [ "$srv" = "fork_server" ] && is_windows; then
        echo "  fork_server skipped (no fork on Windows)"
        continue
    fi
    if ! start_server "$srv"; then fail=1; continue; fi
    if runbin echo_client -p "$PORT" -m "hello-$srv" -n 3; then
        echo "  $srv ok"
    else
        echo "  $srv FAILED"
        fail=1
    fi
    stop_server
done

if start_server frame_server; then
    ok=1
    runbin frame_client -p "$PORT" -m "frame" -n 3 || ok=0
    runbin frame_client -p "$PORT" -m "burst" -n 8 -B || ok=0
    runbin frame_client -p "$PORT" -s 32000 -n 2 || ok=0
    if [ "$ok" = 1 ]; then
        echo "  frame_server ok"
    else
        echo "  frame_server FAILED"
        fail=1
    fi
    stop_server
else
    fail=1
fi

if [ "$fail" != 0 ]; then
    echo "smoke: FAILED"
    exit 1
fi
echo "smoke: ok"
