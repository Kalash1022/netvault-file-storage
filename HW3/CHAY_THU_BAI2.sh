#!/bin/sh
set -eu
cd "$(dirname "$0")/Bai2"
make
./server 15502 > server_bai2.log 2>&1 &
server_pid=$!
trap 'kill "$server_pid" 2>/dev/null || true' EXIT INT TERM
sleep 1
printf 'dns.google\n8.8.8.8\nlequangloi-20235767.invalid\n259.12.34.12\n1.2.3\n\n' |
    ./client 127.0.0.1 15502
kill "$server_pid" 2>/dev/null || true
wait "$server_pid" 2>/dev/null || true
trap - EXIT INT TERM
echo "--- SERVER LOG ---"
cat server_bai2.log
