#!/bin/sh
set -eu
cd "$(dirname "$0")"
make
./server 15761 > server_bai1.log 2>&1 &
server_pid=$!
trap 'kill "$server_pid" 2>/dev/null || true' EXIT INT TERM
sleep 1
printf '%s\n' 'Le Quang Loi 20235767 - HW6 Bai 1'
printf '%s\n' 'Test input: mau_LeQuangLoi_20235767.txt; key: 3'
./client 127.0.0.1 15761
kill "$server_pid" 2>/dev/null || true
wait "$server_pid" 2>/dev/null || true
trap - EXIT INT TERM
cat server_bai1.log
