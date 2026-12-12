#!/bin/sh
set -eu
TASK_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK_DIR=$(mktemp -d /tmp/hw8_bai1_demo_XXXXXX)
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
"$TASK_DIR/server" 15813 >server.log 2>&1 &
SERVER_PID=$!
sleep 1
kill -0 "$SERVER_PID"
printf 'LE QUANG LOI - 20235767 | HW8 BAI 1\n'
printf 'SERVER: ./server 15813 | CLIENT: ./client 127.0.0.1 15813\n\n'
for query in 1ab23c 123 abc '123abc#' 'LeQuangLoi20235767'; do
    printf 'INPUT: %s\nOUTPUT:\n' "$query"
    printf '%s\n\n' "$query" |
        "$TASK_DIR/client" 127.0.0.1 15813 >client.log
    sed -n -e '/^Input: /{s/^Input: //;p;d;}' -e '/^[0-9A-Za-z][0-9A-Za-z]*$/p' client.log
    printf '\n'
done
printf 'SERVER LOG - real writev() calls\n'
cat server.log
