import hashlib
import pathlib
import shutil
import socket
import struct
import subprocess
import tempfile
import time

ROOT = pathlib.Path(__file__).parent / "HW4"
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def start_server(folder, port, cwd):
    proc = subprocess.Popen(
        [str(ROOT / folder / "server.exe"), str(port)],
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        creationflags=NO_WINDOW,
    )
    time.sleep(0.3)
    assert proc.poll() is None, f"{folder} server failed to start"
    return proc


def stop_server(proc):
    proc.terminate()
    return proc.communicate(timeout=5)[0]


def run_client(folder, port, data, cwd):
    return subprocess.run(
        [str(ROOT / folder / "client.exe"), "127.0.0.1", str(port)],
        input=data,
        capture_output=True,
        text=True,
        cwd=cwd,
        timeout=45,
        creationflags=NO_WINDOW,
    )


with tempfile.TemporaryDirectory(dir=ROOT) as temp:
    temp = pathlib.Path(temp)
    p = start_server("Bai1", 15641, temp)
    try:
        r1 = run_client("Bai1", 15641,
                        "1a2b3cd\nLeQuangLoi20235767\n123\nabcd\nAb15CD$\n\n", temp)
        assert r1.returncode == 0, r1.stderr
        for value in ["123\nabcd", "20235767\nLeQuangLoi", "Error"]:
            assert value in r1.stdout, (value, r1.stdout)
        # A TCP request is length-prefixed. Fragmenting the bytes must work.
        with socket.create_connection(("127.0.0.1", 15641), timeout=3) as s:
            raw = struct.pack("!I", 8) + b"Loi20235"
            for byte in raw:
                s.sendall(bytes([byte]))
            head = s.recv(4)
            while len(head) < 4:
                head += s.recv(4 - len(head))
            size = struct.unpack("!I", head)[0]
            payload = b""
            while len(payload) < size:
                payload += s.recv(size - len(payload))
            assert payload == b"20235\nLoi", payload
    finally:
        server1 = stop_server(p)

    source = temp / "LeQuangLoi_20235767.bin"
    data = bytes(range(256)) * 1000
    source.write_bytes(data)
    empty = temp / "empty_20235767.dat"
    empty.write_bytes(b"")
    big = temp / "big_20235767.bin"
    with big.open("wb") as file:
        file.truncate(100 * 1024 * 1024)
    p = start_server("Bai2", 15642, temp)
    try:
        paths = f"{source}\n{temp / 'missing_20235767.rar'}\n{source}\n{empty}\n{big}\n\n"
        r2 = run_client("Bai2", 15642, paths, temp)
        assert r2.returncode == 0, r2.stderr
        assert r2.stdout.count("Successful transfering") == 3, r2.stdout
        assert "Error: File not found" in r2.stdout, r2.stdout
        assert "Error: File is existent on server" in r2.stdout, r2.stdout
        uploaded = temp / "uploads"
        assert hashlib.sha256((uploaded / source.name).read_bytes()).digest() == hashlib.sha256(data).digest()
        assert (uploaded / empty.name).stat().st_size == 0
        assert (uploaded / big.name).stat().st_size == 100 * 1024 * 1024

        # Announce more bytes than sent and then close the connection.
        with socket.create_connection(("127.0.0.1", 15642), timeout=3) as s:
            name = b"interrupted_20235767.avi"
            s.sendall(struct.pack("!I", len(name)) + name + struct.pack("!Q", 100000))
            assert s.recv(1) == b"\x01"
            s.sendall(b"only a small fragment")
        time.sleep(0.3)
        assert not (uploaded / "interrupted_20235767.avi").exists()
    finally:
        server2 = stop_server(p)

for folder, program, args in [
    ("Bai1", "server", []),
    ("Bai1", "client", ["127.0.0.1", "0"]),
    ("Bai2", "server", ["65536"]),
    ("Bai2", "client", ["bad_ip", "5500"]),
]:
    r = subprocess.run([str(ROOT / folder / (program + ".exe")), *args],
                       capture_output=True, text=True, timeout=3,
                       creationflags=NO_WINDOW)
    assert r.returncode != 0, (folder, program, args)

(ROOT / "KET_QUA_BAI1.txt").write_text(
    "LE QUANG LOI - 20235767 - HW4 BAI 1\n\nCLIENT\n" + r1.stdout +
    "\nSERVER\n" + server1 + "\nPASS: TCP fragmented-byte test\n",
    encoding="utf-8",
)
(ROOT / "KET_QUA_BAI2.txt").write_text(
    "LE QUANG LOI - 20235767 - HW4 BAI 2\n\nCLIENT\n" + r2.stdout +
    "\nSERVER\n" + server2 +
    "\nPASS: 256 KB binary checksum, 0-byte file, 100 MB file, interrupted transfer cleanup\n",
    encoding="utf-8",
)
print("PASS: Bai 1 five input cases and fragmented TCP request")
print("PASS: Bai 2 binary, empty, 100 MB, missing, duplicate, interrupted")
print("PASS: four invalid command-line cases")
