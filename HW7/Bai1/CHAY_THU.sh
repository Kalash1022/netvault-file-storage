#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$SCRIPT_DIR"
if [ "$#" -gt 0 ]; then PORT=$1; else PORT=15771; fi

if command -v gcc >/dev/null 2>&1 && command -v make >/dev/null 2>&1; then
    make
elif [ ! -x ./server ] || [ ! -x ./client ]; then
    echo "Need GCC and make, or the included Linux x86_64 binaries." >&2
    exit 1
fi

LOG_FILE=$(mktemp)
./server "$PORT" >"$LOG_FILE" 2>&1 &
SERVER_PID=$!
cleanup() {
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
    printf '\n--- SERVER LOG ---\n'
    cat "$LOG_FILE"
    rm -f "$LOG_FILE"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' HUP TERM
sleep 1
if ! kill -0 "$SERVER_PID" 2>/dev/null; then
    echo "Server could not start. Check port $PORT." >&2
    exit 1
fi
./client 127.0.0.1 "$PORT"
