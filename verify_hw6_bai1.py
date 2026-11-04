import concurrent.futures
import pathlib
import socket
import struct
import subprocess
import tempfile
import time

ROOT = pathlib.Path(__file__).parent / "HW6" / "Bai1"
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def exact(sock, count):
    result = bytearray()
    while len(result) < count:
        chunk = sock.recv(count - len(result))
        if not chunk:
            raise ConnectionError("TCP connection closed early")
        result.extend(chunk)
    return bytes(result)


def packet(opcode, payload):
    return struct.pack("!BH", opcode, len(payload)) + payload


def call(port, opcode, key, data, fragmented=False):
    with socket.create_connection(("127.0.0.1", port), timeout=10) as sock:
        key_packet = packet(opcode, str(key).encode("ascii"))
        if fragmented:
            for byte in key_packet:
                sock.sendall(bytes([byte]))
        else:
            sock.sendall(key_packet)
        for start in range(0, len(data), 8192):
            sock.sendall(packet(2, data[start:start + 8192]))
        sock.sendall(packet(2, b""))
        answer = bytearray()
        while True:
            op, length = struct.unpack("!BH", exact(sock, 3))
            if op == 3:
                raise AssertionError("Server returned error")
            assert op == 2
            if length == 0:
                return bytes(answer)
            answer.extend(exact(sock, length))


with tempfile.TemporaryDirectory(dir=ROOT.parent) as work:
    work = pathlib.Path(work)
    port = 15661
    server = subprocess.Popen([str(ROOT / "server.exe"), str(port)],
                              cwd=work, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True,
                              creationflags=NO_WINDOW)
    try:
        time.sleep(0.25)
        assert server.poll() is None
        plain = b"Le Quang Loi 20235767: Hello, Zebra! XYZ abc xyz.\r\n"
        expected = b"Oh Txdqj Orl 20235767: Khoor, Cheud! ABC def abc.\r\n"
        encrypted = call(port, 0, 3, plain, fragmented=True)
        assert encrypted == expected, encrypted
        assert call(port, 1, 3, encrypted) == plain
        assert call(port, 0, 7, b"") == b""
        binary = bytes(range(256)) * 800
        shifted = call(port, 0, 13, binary)
        assert shifted != binary
        assert call(port, 1, 13, shifted) == binary

        # Several client connections must be handled concurrently by threads.
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
            results = list(pool.map(lambda n: call(port, 0, n, plain), range(8)))
        assert len(results) == 8
        for n, result in enumerate(results):
            assert call(port, 1, n, result) == plain

        input_file = work / "LeQuangLoi_20235767.txt"
        input_file.write_bytes(plain)
        client = subprocess.run([str(ROOT / "client.exe"), "127.0.0.1", str(port)],
                                cwd=work, input=f"1\n3\n{input_file}\n3\n",
                                text=True, capture_output=True, timeout=15,
                                creationflags=NO_WINDOW)
        assert client.returncode == 0, client.stderr
        assert "Successful encryption" in client.stdout, client.stdout
        output = work / "output" / (input_file.name + ".enc")
        assert output.read_bytes() == expected
        decrypted = subprocess.run([str(ROOT / "client.exe"), "127.0.0.1", str(port)],
                                   cwd=work, input=f"2\n3\n{output}\n3\n",
                                   text=True, capture_output=True, timeout=15,
                                   creationflags=NO_WINDOW)
        assert decrypted.returncode == 0, decrypted.stderr
        assert (work / "output" / (output.name + ".dec")).read_bytes() == plain
    finally:
        server.terminate()
        server_log = server.communicate(timeout=5)[0]
    leftovers = list((work / "server_files").iterdir())
    assert not leftovers, leftovers

log = (
    "LE QUANG LOI - 20235767 - HW6 BAI 1\n\n"
    "Input: Le Quang Loi 20235767: Hello, Zebra! XYZ abc xyz.\n"
    "Key: 3\n"
    "Encrypted: Oh Txdqj Orl 20235767: Khoor, Cheud! ABC def abc.\n"
    "Decrypted: Le Quang Loi 20235767: Hello, Zebra! XYZ abc xyz.\n\n"
    "PASS: empty file, binary file 204800 bytes, 8 concurrent clients\n"
    "PASS: TCP key frame fragmented into single bytes\n"
    "PASS: temporary server files cleaned up\n\n"
    "CLI ENCRYPT\n" + client.stdout +
    "\nCLI DECRYPT\n" + decrypted.stdout +
    "\nSERVER LOG\n" + server_log
)
(ROOT.parent / "KET_QUA_BAI1.txt").write_text(log, encoding="utf-8")
print("PASS: Caesar encrypt/decrypt, binary and empty file")
print("PASS: eight simultaneous clients, fragmented TCP frame, server cleanup")
print("PASS: interactive client encrypt/decrypt")
