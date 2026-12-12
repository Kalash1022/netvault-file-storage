#!/bin/sh
set -eu
TASK_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK_DIR=$(mktemp -d /tmp/hw8_bai2_demo_XXXXXX)
SERVER_PID=
cleanup() {
    if [ -n "$SERVER_PID" ]; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi
    rm -rf -- "$WORK_DIR"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' HUP TERM
cd "$WORK_DIR"
"$TASK_DIR/server" 15814 >server.log 2>&1 &
SERVER_PID=$!
sleep 1
kill -0 "$SERVER_PID"
printf 'LE QUANG LOI - 20235767 | HW8 BAI 2\n'
printf 'SERVER: ./server 15814 | CLIENT: ./client 127.0.0.1 15814\n\n'
for query in localhost 127.0.0.1 google.com lequangloi20235767.invalid 259.12.34.12; do
    printf 'INPUT: %s\n' "$query"
    printf '%s\n\n' "$query" |
        "$TASK_DIR/client" 127.0.0.1 15814 >client.log
    sed -n 's/^Input: //p; /^Alias /p; /^[0-9][0-9.]*$/p' client.log
done
printf '\nLIVE DNS: addresses/PTR records may differ from the PDF.\n'
printf '\nSERVER LOG - real SIGIO notifications\n'
head -2 server.log
grep 'SIGIO received' server.log | head -5
