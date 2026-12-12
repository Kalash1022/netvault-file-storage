#!/usr/bin/env python3
"""HW7 Bai 2 integration checks. Linux: python3 verify_hw7_bai2.py."""
from pathlib import Path
import argparse
from concurrent.futures import ThreadPoolExecutor
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parent
TASK = ROOT / "HW7" / "Bai2"
USER = "LeQuangLoi20235767"
PASSWORD = "Loi20235767"
DEMO = "demo20235767"
RESET = "reset20235767"
LOCKED = "locked20235767"
IDENTITY = "LE QUANG LOI - 20235767"


class Peer:
    def __init__(self, port):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=4)
        self.sock.settimeout(4)
        self.file = self.sock.makefile("rb")
        assert self.read() == "OK CONNECTED"

    def read(self):
        line = self.file.readline(1024)
        if not line.endswith(b"\n"):
            raise AssertionError("Disconnected or incomplete response: " + repr(line))
        return line.rstrip(b"\r\n").decode()

    def command(self, text):
        self.sock.sendall(text.encode() + b"\n")
        return self.read()

    def close(self):
        self.file.close()
        self.sock.close()

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--skip-build", action="store_true")
    parser.add_argument("--port", type=int, default=0)
    args = parser.parse_args()
    if not args.skip_build:
        subprocess.run(["make", "-C", str(TASK)], check=True)
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", args.port))
        port = sock.getsockname()[1]
    print(IDENTITY + " | HW7 BAI 2 | TCP select()")
    print("Rule: 1 session/client; same account on many clients; lock on wrong password #4.")
    print(f"Input account: {USER} / {PASSWORD}")
    logs = []
    server = None
    with tempfile.TemporaryDirectory(prefix="hw7_bai2_") as temporary:
        work = Path(temporary)
        account_file = work / "account.txt"
        account_file.write_text((TASK / "account.txt").read_text())
        def start():
            process = subprocess.Popen([str(TASK / "server"), str(port)],
                                       cwd=work, stdout=subprocess.PIPE,
                                       stderr=subprocess.STDOUT, text=True)
            deadline = time.monotonic() + 8
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    raise AssertionError("Server stopped: " + process.communicate()[0])
                try:
                    Peer(port).close()
                    return process
                except OSError:
                    time.sleep(.03)
            process.terminate()
            process.communicate(timeout=3)
            raise AssertionError("Server did not start")

        def stop():
            nonlocal server
            if server is not None:
                server.terminate()
                try:
                    output, _ = server.communicate(timeout=5)
                except subprocess.TimeoutExpired:
                    server.kill()
                    output, _ = server.communicate()
                logs.append(output)
                server = None

        try:
            server = start()
            with Peer(port) as one, Peer(port) as two:
                assert one.command("LOGOUT") == "ERR NOT_LOGGED_IN"
                print("PASS: logout before login is rejected")
                assert one.command(f"LOGIN {USER} {PASSWORD}") == f"OK LOGIN {USER}"
                assert two.command(f"LOGIN {USER} {PASSWORD}") == f"OK LOGIN {USER}"
                print("PASS: same account logged in on two simultaneous clients")
                assert one.command(f"LOGIN {RESET} reset123") == "ERR ALREADY_LOGGED_IN"
                print("PASS: each client can hold only one authenticated account")
                assert one.command("LOGOUT") == "OK LOGOUT"
                assert two.command(f"LOGIN {RESET} reset123") == "ERR ALREADY_LOGGED_IN"
                assert one.command(f"LOGIN {RESET} reset123") == f"OK LOGIN {RESET}"
                assert one.command("LOGOUT") == "OK LOGOUT"
                assert two.command("LOGOUT") == "OK LOGOUT"
                print("PASS: logout is local to one client; login again succeeds")

            with Peer(port) as peer:
                assert peer.command("LOGIN unknown2023 x") == "ERR ACCOUNT_NOT_FOUND"
                assert peer.command(f"LOGIN {LOCKED} locked123") == "ERR ACCOUNT_LOCKED"
                print("PASS: nonexistent and initially locked accounts")
                peer.sock.sendall(b"LOG")
                time.sleep(.03)
                peer.sock.sendall(b"OUT\r\n")
                assert peer.read() == "ERR NOT_LOGGED_IN"
                peer.sock.sendall(b"LOGOUT\nLOGOUT\n")
                assert peer.read() == "ERR NOT_LOGGED_IN"
                assert peer.read() == "ERR NOT_LOGGED_IN"
                print("PASS: fragmented TCP command, CRLF, and coalesced commands")
                for data in (b"LOGIN\n", b"X\n", b"A" * 600 + b"\n", b"LOGOUT\x00junk\n"):
                    peer.sock.sendall(data)
                    assert peer.read() == "ERR BAD_REQUEST"
                assert peer.command("LOGOUT") == "ERR NOT_LOGGED_IN"
                print("PASS: malformed, oversized, and embedded-NUL requests; parser recovers")

            with Peer(port) as slow:
                slow.sock.sendall(b"LOGIN ")
                with Peer(port) as other:
                    assert other.command(f"LOGIN {USER} {PASSWORD}") == f"OK LOGIN {USER}"
                print("PASS: incomplete request does not block another client")
            with Peer(port) as slow_reader:
                slow_reader.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)
                try:
                    slow_reader.sock.sendall(b"LOGOUT\n" * 50000)
                except OSError:
                    pass  # A full output queue is allowed to drop this stalled peer.
                with Peer(port) as other:
                    assert other.command(f"LOGIN {USER} {PASSWORD}") == f"OK LOGIN {USER}"
            print("PASS: nonreading client with pipelined requests does not block others")


            def concurrent_login(_):
                with Peer(port) as peer:
                    assert peer.command(f"LOGIN {USER} {PASSWORD}") == f"OK LOGIN {USER}"
                    assert peer.command("LOGOUT") == "OK LOGOUT"
            with ThreadPoolExecutor(max_workers=8) as pool:
                list(pool.map(concurrent_login, range(8)))
            print("PASS: 8 concurrent login/logout clients")

            with Peer(port) as peer:
                for number in range(1, 4):
                    assert peer.command(f"LOGIN {RESET} wrong") == f"ERR WRONG_PASSWORD {number}/4"
                assert peer.command(f"LOGIN {RESET} reset123") == f"OK LOGIN {RESET}"
                assert peer.command("LOGOUT") == "OK LOGOUT"
                assert peer.command(f"LOGIN {RESET} wrong") == "ERR WRONG_PASSWORD 1/4"
            print("PASS: correct login after 3 failures resets the failure counter")

            for number in range(1, 5):
                with Peer(port) as peer:
                    actual = peer.command(f"LOGIN {DEMO} wrong")
                    expected = f"ERR WRONG_PASSWORD {number}/4" if number < 4 else "ERR ACCOUNT_LOCKED"
                    assert actual == expected
                    print(f"Input: {DEMO} / wrong, client #{number} -> {actual}")
            with Peer(port) as peer:
                assert peer.command(f"LOGIN {DEMO} demo123") == "ERR ACCOUNT_LOCKED"
            assert f"{DEMO} demo123 0" in account_file.read_text()
            print("PASS: failures accumulate across clients; 4th failure locks and saves Status=0")

            with Peer(port) as quitter:
                assert quitter.command("QUIT") == "OK BYE"
                assert quitter.file.read(1) == b""
            print("PASS: graceful QUIT response and connection close")

            stop()
            server = start()
            with Peer(port) as peer:
                assert peer.command(f"LOGIN {DEMO} demo123") == "ERR ACCOUNT_LOCKED"
                assert peer.command(f"LOGIN {USER} {PASSWORD}") == f"OK LOGIN {USER}"
            print("PASS: locked status survives server restart; other account remains active")

            inputs = f"1\n{USER}\n{PASSWORD}\n2\n3\n"
            result = subprocess.run([str(TASK/"client"), "127.0.0.1", str(port)],
                                    input=inputs, text=True, cwd=work, capture_output=True, timeout=5)
            assert result.returncode == 0, result.stderr
            assert "Login successful: " + USER in result.stdout
            assert "Logout successful" in result.stdout
            print("PASS: real interactive client login/logout")
            print("\n--- REAL CLIENT OUTPUT ---\n" + result.stdout)
            print("--- PERSISTED ACCOUNT FILE ---\n" + account_file.read_text())
        finally:
            stop()
    for number, output in enumerate(logs, 1):
        print(f"--- SERVER RUN {number} ---\n{output}", end="")


if __name__ == "__main__":
    main()
