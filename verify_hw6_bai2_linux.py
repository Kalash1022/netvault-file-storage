import concurrent.futures
import pathlib
import socket
import subprocess
import tempfile
import time

ROOT = pathlib.Path(__file__).parent / "HW6" / "Bai2"
INITIAL = "LeQuangLoi20235767 Loi20235767 1\ndemo123 pass123 1\nlocked_demo locked123 0\n"
PORT = 15665
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def wsl_path(path):
    return "/mnt/host/d/" + str(path)[3:].replace("\\", "/")


def start_server(work):
    proc = subprocess.Popen(
        ["wsl.exe", "-d", "docker-desktop", "--cd", wsl_path(work),
         "--exec", wsl_path(ROOT / "server"), str(PORT)],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        creationflags=NO_WINDOW,
    )
    time.sleep(0.5)
    assert proc.poll() is None, "Linux fork server failed to start"
    return proc


def connect():
    sock = socket.create_connection(("127.0.0.1", PORT), timeout=5)
    file = sock.makefile("rb")
    assert file.readline().strip() == b"OK CONNECTED"
    return sock, file


def request(sock, file, command):
    sock.sendall((command + "\n").encode("ascii"))
    answer = file.readline().decode("ascii").strip()
    assert answer, "Connection ended before answer"
    return answer


with tempfile.TemporaryDirectory(dir=ROOT.parent) as work:
    work = pathlib.Path(work)
    (work / "account.txt").write_text(INITIAL, encoding="ascii")
    server = start_server(work)
    try:
        a, af = connect()
        b, bf = connect()
        assert request(a, af, "LOGIN LeQuangLoi20235767 Loi20235767") == "OK LOGIN LeQuangLoi20235767"
        assert request(b, bf, "LOGIN LeQuangLoi20235767 Loi20235767") == "OK LOGIN LeQuangLoi20235767"
        assert request(a, af, "LOGIN demo123 pass123") == "ERR ALREADY_LOGGED_IN"
        assert request(a, af, "LOGOUT") == "OK LOGOUT"
        assert request(a, af, "LOGOUT") == "ERR NOT_LOGGED_IN"
        assert request(a, af, "LOGIN nobody bad") == "ERR ACCOUNT_NOT_FOUND"
        assert request(a, af, "LOGIN locked_demo locked123") == "ERR ACCOUNT_LOCKED"

        # Wrong passwords arrive from separate child processes concurrently.
        def wrong_attempt(index):
            sock, file = connect()
            try:
                return request(sock, file, f"LOGIN demo123 wrong{index}")
            finally:
                file.close(); sock.close()

        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            results = list(pool.map(wrong_attempt, range(4)))
        assert "ERR ACCOUNT_LOCKED" in results, results
        assert sorted(x for x in results if x.startswith("ERR WRONG_PASSWORD")) == [
            "ERR WRONG_PASSWORD 1/4",
            "ERR WRONG_PASSWORD 2/4",
            "ERR WRONG_PASSWORD 3/4",
        ], results
        assert request(a, af, "LOGIN demo123 pass123") == "ERR ACCOUNT_LOCKED"
        assert request(b, bf, "LOGOUT") == "OK LOGOUT"
        a.sendall(b"LOGIN LeQuangLoi20235767 Loi20235767\nLOGOUT\n")
        assert af.readline().strip() == b"OK LOGIN LeQuangLoi20235767"
        assert af.readline().strip() == b"OK LOGOUT"
        request(a, af, "QUIT")
        af.close(); a.close(); bf.close(); b.close()
    finally:
        server.terminate()
        server_log = server.communicate(timeout=5)[0]

    assert "demo123 pass123 0" in (work / "account.txt").read_text(encoding="ascii")
    assert "demo123 4" in (work / "attempts.txt").read_text(encoding="ascii")

    server = start_server(work)
    try:
        c, cf = connect()
        assert request(c, cf, "LOGIN demo123 pass123") == "ERR ACCOUNT_LOCKED"
        request(c, cf, "QUIT")
        cf.close(); c.close()
    finally:
        server.terminate(); server.communicate(timeout=5)

text = (
    "LE QUANG LOI - 20235767 - HW6 BAI 2 REAL LINUX fork() SERVER\n\n"
    "Client A and B simultaneously: OK LOGIN LeQuangLoi20235767\n"
    "Client A second login: ERR ALREADY_LOGGED_IN\n"
    "Client A logout: OK LOGOUT\n"
    "Client A second logout: ERR NOT_LOGGED_IN\n"
    "Unknown user: ERR ACCOUNT_NOT_FOUND\n"
    "Initially locked user: ERR ACCOUNT_LOCKED\n\n"
    "Four wrong passwords from four forked child processes:\n" +
    "\n".join(results) + "\n"
    "Correct password afterwards: ERR ACCOUNT_LOCKED\n"
    "account.txt: demo123 pass123 0\n"
    "attempts.txt: demo123 4\n"
    "After server restart: ERR ACCOUNT_LOCKED\n\n"
    "Two commands in one TCP write: OK LOGIN, then OK LOGOUT\n"
    "PASS: account lock coordinated with fcntl across child processes\n\n"
    "SERVER LOG\n" + server_log
)
(ROOT.parent / "KET_QUA_BAI2_LINUX.txt").write_text(text, encoding="utf-8")
print("PASS: real Linux fork server, two simultaneous clients")
print("PASS: four concurrent failures lock globally; persistent after restart")
