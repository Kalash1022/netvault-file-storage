#!/bin/sh
set -eu
TASK_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK_DIR=$(mktemp -d /tmp/hw7_auth_demo_XXXXXX)
SERVER_PID=
CLIENT_PID=
cleanup() {
    exec 3>&- 2>/dev/null || true
    if [ -n "$CLIENT_PID" ]; then kill "$CLIENT_PID" 2>/dev/null || true; wait "$CLIENT_PID" 2>/dev/null || true; fi
    if [ -n "$SERVER_PID" ]; then kill "$SERVER_PID" 2>/dev/null || true; wait "$SERVER_PID" 2>/dev/null || true; fi
    rm -rf -- "$WORK_DIR"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' HUP TERM
cd "$WORK_DIR"
cp "$TASK_DIR/account.txt" account.txt
"$TASK_DIR/server" 15774 >server.log 2>&1 &
SERVER_PID=$!
sleep 1
kill -0 "$SERVER_PID"
echo 'LE QUANG LOI - 20235767 | HW7 BAI 2 | TCP select()'
echo 'SERVER: ./server 15774 | CLIENT: ./client 127.0.0.1 15774'
echo 'INPUT: UserID=LeQuangLoi20235767  Password=Loi20235767'
echo
mkfifo input1
"$TASK_DIR/client" 127.0.0.1 15774 <input1 >client1.log &
CLIENT_PID=$!
exec 3>input1
printf '1\nLeQuangLoi20235767\nLoi20235767\n' >&3
sleep 1
printf '1\nLeQuangLoi20235767\nLoi20235767\n2\n3\n' |
    "$TASK_DIR/client" 127.0.0.1 15774 >client2.log
grep -q 'Login successful' client1.log
grep -q 'Login successful' client2.log
echo 'CLIENT 1 (still connected) + CLIENT 2: same account'
sed -n 's/.*\(Login successful.*\)/Client 1: \1/p' client1.log
sed -n 's/.*\(Login successful.*\)/Client 2: \1/p' client2.log
sed -n 's/.*\(Logout successful.*\)/Client 2: \1/p' client2.log
printf '1\nreset20235767\nreset123\n2\n3\n' >&3
exec 3>&-
wait "$CLIENT_PID"
CLIENT_PID=
grep -q 'already logged in' client1.log
sed -n 's/.*\(You have already logged in.*\)/Client 1: \1/p' client1.log
sed -n 's/.*\(Logout successful.*\)/Client 1: \1/p' client1.log
echo 'PASS: two clients share one account; one account per client.'
echo
echo 'INPUT: demo20235767 / wrong, repeated 4 times; then correct demo123'
printf '1\ndemo20235767\nwrong\n1\ndemo20235767\nwrong\n1\ndemo20235767\nwrong\n1\ndemo20235767\nwrong\n1\ndemo20235767\ndemo123\n3\n' |
    "$TASK_DIR/client" 127.0.0.1 15774 >lock.log
sed -n -e 's/.*\(Wrong password.*\)/\1/p' -e 's/.*\(Account is locked.*\)/\1/p' lock.log
grep -q '^demo20235767 demo123 0$' account.txt
echo 'SAVED IN account.txt:'
grep '^demo20235767 ' account.txt
echo 'PASS: 4th wrong password locks account, including correct-password retry.'
echo
echo 'SERVER LOG (real requests)'
cat server.log
kill "$SERVER_PID"
wait "$SERVER_PID" 2>/dev/null || true
SERVER_PID=
