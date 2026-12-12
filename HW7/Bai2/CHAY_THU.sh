#!/bin/sh
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
if command -v gcc >/dev/null 2>&1 && command -v make >/dev/null 2>&1; then
    make
elif [ ! -x ./server ] || [ ! -x ./client ]; then
    echo "Need gcc and make, or executable Linux binaries." >&2
    exit 1
fi
PORT=15773
if [ "$#" -gt 0 ]; then PORT=$1; fi
LOG_FILE=$(mktemp)
./server "$PORT" >"$LOG_FILE" 2>&1 &
SERVER_PID=$!
cleanup() {
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
    cat "$LOG_FILE"
    rm -f "$LOG_FILE"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' HUP TERM
sleep 1
if ! kill -0 "$SERVER_PID" 2>/dev/null; then exit 1; fi
./client 127.0.0.1 "$PORT"
