#!/bin/sh
# Run the real client/server and print personalized input/output for screenshots.
set -eu
TASK_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK_DIR=$(mktemp -d /tmp/hw7_demo_XXXXXX)
PORT=15772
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

if [ ! -x "$TASK_DIR/server" ] || [ ! -x "$TASK_DIR/client" ]; then
    echo "Build first: cd Bai1 && make" >&2
    exit 1
fi
cp "$TASK_DIR/mau_LeQuangLoi_20235767.txt" "$WORK_DIR/"
cd "$WORK_DIR"
"$TASK_DIR/server" "$PORT" >server.log 2>&1 &
SERVER_PID=$!
sleep 1
if ! kill -0 "$SERVER_PID" 2>/dev/null; then
    cat server.log
    exit 1
fi
printf 'LE QUANG LOI - 20235767 | HW7 BAI 1 | TCP + poll()\n'
printf 'SERVER: ./server %s | CLIENT: ./client 127.0.0.1 %s\n' "$PORT" "$PORT"
printf '\nINPUT FILE: '
cat mau_LeQuangLoi_20235767.txt
printf 'INPUT: Encrypt (1), key=3, file=mau_LeQuangLoi_20235767.txt\n'
printf 'INPUT: Decrypt (2), key=3, file=output/mau_LeQuangLoi_20235767.txt.enc\n\n'
printf '1\n3\nmau_LeQuangLoi_20235767.txt\n2\n3\noutput/mau_LeQuangLoi_20235767.txt.enc\n3\n' |
    "$TASK_DIR/client" 127.0.0.1 "$PORT"
printf '\nENCRYPTED: '
cat output/mau_LeQuangLoi_20235767.txt.enc
printf 'DECRYPTED: '
cat output/mau_LeQuangLoi_20235767.txt.enc.dec
cmp mau_LeQuangLoi_20235767.txt output/mau_LeQuangLoi_20235767.txt.enc.dec
printf 'PASS: decrypted file is byte-for-byte equal to input.\n'
if [ -n "$(ls -A server_files)" ]; then
    echo "FAIL: temporary server files remain" >&2
    exit 1
fi
printf 'PASS: server_files is empty after both transfers.\n'
kill "$SERVER_PID"
wait "$SERVER_PID" 2>/dev/null || true
SERVER_PID=
printf '\nSERVER LOG\n'
cat server.log
