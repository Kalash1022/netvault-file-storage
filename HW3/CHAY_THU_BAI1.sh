#!/bin/sh
set -eu
cd "$(dirname "$0")/Bai1"
make
./server 15501 > server_bai1.log 2>&1 &
server_pid=$!
trap 'kill "$server_pid" 2>/dev/null || true' EXIT INT TERM
sleep 1
printf '1a2b3cd\nLeQuangLoi20235767\n123\nabcd\nAb15CD$\n\n' |
    ./client 127.0.0.1 15501
kill "$server_pid" 2>/dev/null || true
wait "$server_pid" 2>/dev/null || true
trap - EXIT INT TERM
echo "--- SERVER LOG ---"
cat server_bai1.log
