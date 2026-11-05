#!/usr/bin/env bash
# Twenty clients at once, each with five round trips. Catches lost accepts,
# fd leaks and the classic "address of a stack variable passed to a thread".

set -u
# shellcheck source=common.sh
. "$(dirname "$0")/common.sh"

fail=0
clients=20
roundtrips=5

for srv in thread_server select_server; do
    if ! start_server "$srv"; then fail=1; continue; fi
    pids=()
    for i in $(seq 1 "$clients"); do
        runbin echo_client -p "$PORT" -m "client-$i" -n "$roundtrips" >/dev/null 2>&1 &
        pids+=("$!")
    done
    bad=0
    for pid in "${pids[@]}"; do
        if ! wait "$pid"; then bad=$((bad + 1)); fi
    done
    if [ "$bad" = 0 ]; then
        echo "  $srv: $clients clients x $roundtrips ok"
    else
        echo "  $srv: $bad client(s) failed"
        fail=1
    fi
    stop_server
done

if [ "$fail" != 0 ]; then
    echo "stress: FAILED"
    exit 1
fi
echo "stress: ok"
