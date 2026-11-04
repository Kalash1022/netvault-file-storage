import pathlib
import shutil
import socket
import subprocess
import tempfile
import time

ROOT = pathlib.Path(__file__).parent / "HW6" / "Bai2"
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
INITIAL = "LeQuangLoi20235767 Loi20235767 1\ndemo123 pass123 1\nlocked_demo locked123 0\n"


def connect(port):
    sock = socket.create_connection(("127.0.0.1", port), timeout=4)
    file = sock.makefile("rb")
    assert file.readline().strip() == b"OK CONNECTED"
    return sock, file


def request(sock, file, line, fragment=False):
    raw = (line + "\n").encode("ascii")
    if fragment:
        for byte in raw:
            sock.sendall(bytes([byte]))
    else:
        sock.sendall(raw)
    return file.readline().decode("ascii").strip()


with tempfile.TemporaryDirectory(dir=ROOT) as temp:
    temp = pathlib.Path(temp)
    (temp / "account.txt").write_text(INITIAL, encoding="ascii")
    port = 15662
    proc = subprocess.Popen([str(ROOT / "server.exe"), str(port)], cwd=temp,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, creationflags=NO_WINDOW)
    try:
        time.sleep(0.25)
        assert proc.poll() is None
        a, af = connect(port)
        b, bf = connect(port)
        assert request(a, af, "LOGIN LeQuangLoi20235767 Loi20235767", True) == "OK LOGIN LeQuangLoi20235767"
        assert request(b, bf, "LOGIN LeQuangLoi20235767 Loi20235767") == "OK LOGIN LeQuangLoi20235767"
        assert request(a, af, "LOGIN demo123 pass123") == "ERR ALREADY_LOGGED_IN"
        assert request(a, af, "LOGOUT") == "OK LOGOUT"
        assert request(a, af, "LOGOUT") == "ERR NOT_LOGGED_IN"
        assert request(a, af, "LOGIN nobody pass123") == "ERR ACCOUNT_NOT_FOUND"
        assert request(a, af, "LOGIN locked_demo locked123") == "ERR ACCOUNT_LOCKED"
        assert request(a, af, "LOGIN LeQuangLoi20235767 incorrect") == "ERR WRONG_PASSWORD 1/4"
        assert request(a, af, "LOGIN LeQuangLoi20235767 Loi20235767") == "OK LOGIN LeQuangLoi20235767"
        assert request(a, af, "LOGOUT") == "OK LOGOUT"
        assert request(a, af, "LOGIN LeQuangLoi20235767 incorrect") == "ERR WRONG_PASSWORD 1/4"
        assert request(a, af, "LOGIN LeQuangLoi20235767 Loi20235767") == "OK LOGIN LeQuangLoi20235767"
        assert request(a, af, "LOGOUT") == "OK LOGOUT"
        assert request(a, af, "LOGIN demo123 wrong1") == "ERR WRONG_PASSWORD 1/4"
        assert request(a, af, "LOGIN demo123 wrong2") == "ERR WRONG_PASSWORD 2/4"
        assert request(a, af, "LOGIN demo123 wrong3") == "ERR WRONG_PASSWORD 3/4"
        assert request(a, af, "LOGIN demo123 wrong4") == "ERR ACCOUNT_LOCKED"
        assert request(a, af, "LOGIN demo123 pass123") == "ERR ACCOUNT_LOCKED"
        assert request(b, bf, "LOGOUT") == "OK LOGOUT"
        assert request(a, af, "LOGIN LeQuangLoi20235767 Loi20235767") == "OK LOGIN LeQuangLoi20235767"
        # Several requests delivered together must each receive one answer.
        a.sendall(b"LOGOUT\nLOGOUT\n")
        assert af.readline().strip() == b"OK LOGOUT"
        assert af.readline().strip() == b"ERR NOT_LOGGED_IN"
        assert request(a, af, "QUIT") == "OK BYE"
        af.close(); a.close()
        bf.close(); b.close()
    finally:
        proc.terminate()
        server_log = proc.communicate(timeout=5)[0]

    saved = (temp / "account.txt").read_text(encoding="ascii")
    assert "demo123 pass123 0" in saved
    assert "LeQuangLoi20235767 Loi20235767 1" in saved

    # Restart must preserve the locked status.
    proc = subprocess.Popen([str(ROOT / "server.exe"), str(port)], cwd=temp,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, creationflags=NO_WINDOW)
    try:
        time.sleep(0.25)
        c, cf = connect(port)
        assert request(c, cf, "LOGIN demo123 pass123") == "ERR ACCOUNT_LOCKED"
        assert request(c, cf, "QUIT") == "OK BYE"
        cf.close(); c.close()
    finally:
        proc.terminate(); proc.communicate(timeout=5)

    # Exercise the actual interactive client too.
    proc = subprocess.Popen([str(ROOT / "server.exe"), str(port)], cwd=temp,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, creationflags=NO_WINDOW)
    try:
        time.sleep(0.25)
        client = subprocess.run([str(ROOT / "client.exe"), "127.0.0.1", str(port)],
                                input="1\nLeQuangLoi20235767\nLoi20235767\n1\ndemo123\npass123\n2\n2\n3\n",
                                text=True, capture_output=True, timeout=10,
                                creationflags=NO_WINDOW)
        assert client.returncode == 0, client.stderr
        assert "Login successful: LeQuangLoi20235767" in client.stdout
        assert "You have already logged in on this client" in client.stdout
        assert "Logout successful" in client.stdout
        assert "You have not logged in" in client.stdout
    finally:
        proc.terminate(); proc.communicate(timeout=5)

result = (
    "LE QUANG LOI - 20235767 - IT4062 HW6 BAI 2\n"
    "WINDOWS BEHAVIOR DEMO: select(), NOT fork()\n\n"
    "TWO SIMULTANEOUS TCP CLIENTS\n"
    "Client A: LOGIN LeQuangLoi20235767 -> OK LOGIN\n"
    "Client B: LOGIN LeQuangLoi20235767 -> OK LOGIN\n"
    "Client A: LOGIN demo123 -> ERR ALREADY_LOGGED_IN\n"
    "Client A: LOGOUT -> OK LOGOUT\n"
    "Client A: LOGOUT -> ERR NOT_LOGGED_IN\n"
    "Client A: LOGIN nobody -> ERR ACCOUNT_NOT_FOUND\n"
    "Client A: LOGIN locked_demo -> ERR ACCOUNT_LOCKED\n\n"
    "Correct password resets the wrong-password counter -> PASS\n\n"
    "WRONG PASSWORD FOR demo123\n"
    "Attempt 1 -> ERR WRONG_PASSWORD 1/4\n"
    "Attempt 2 -> ERR WRONG_PASSWORD 2/4\n"
    "Attempt 3 -> ERR WRONG_PASSWORD 3/4\n"
    "Attempt 4 -> ERR ACCOUNT_LOCKED\n"
    "Correct password afterwards -> ERR ACCOUNT_LOCKED\n"
    "Restart server -> demo123 still locked (account.txt status 0)\n\n"
    "TCP BYTE STREAM\n"
    "Fragmented LOGIN delivered one byte at a time -> OK LOGIN\n"
    "Two LOGOUT commands sent in one TCP write -> two distinct responses\n\n"
    "INTERACTIVE CLIENT\n" + client.stdout + "\nSERVER LOG\n" + server_log
)
(ROOT.parent / "KET_QUA_BAI2_WINDOWS.txt").write_text(result, encoding="utf-8")
print("PASS: Windows demo simultaneous clients and lock after fourth wrong password")
print("PASS: persistent lock, fragmented/coalesced TCP commands, interactive client")
