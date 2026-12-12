#!/bin/sh
set -eu
cd "$(dirname "$0")"
make
./server 15762 > server_bai2.log 2>&1 &
server_pid=$!
trap 'kill "$server_pid" 2>/dev/null || true' EXIT INT TERM
sleep 1
printf '%s\n' 'Le Quang Loi 20235767 - HW6 Bai 2 fork() server'
printf '%s\n' 'Account: LeQuangLoi20235767 / Loi20235767'
./client 127.0.0.1 15762
kill "$server_pid" 2>/dev/null || true
wait "$server_pid" 2>/dev/null || true
trap - EXIT INT TERM
cat server_bai2.log
