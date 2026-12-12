#!/usr/bin/env python3
"""Integration checks for HW7 Bài 1. Run this script from the repository root."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parent
TASK_DIR = ROOT / "HW7" / "Bai1"
SERVER = TASK_DIR / "server"
CLIENT = TASK_DIR / "client"
CHUNK_SIZE = 8192
OP_ENCRYPT = 0
OP_DECRYPT = 1
OP_DATA = 2
OP_ERROR = 3


def transformed(data: bytes, key: int, decrypt: bool = False) -> bytes:
    shift = (-key if decrypt else key) % 26
    result = bytearray(data)
    for index, value in enumerate(result):
        if 65 <= value <= 90:
            result[index] = 65 + (value - 65 + shift) % 26
        elif 97 <= value <= 122:
            result[index] = 97 + (value - 97 + shift) % 26
    return bytes(result)


def recv_exact(sock: socket.socket, length: int) -> bytes:
    chunks = bytearray()
    while len(chunks) < length:
        piece = sock.recv(length - len(chunks))
        if not piece:
            raise AssertionError("connection closed before a complete frame arrived")
        chunks.extend(piece)
    return bytes(chunks)


def send_fragmented(sock: socket.socket, data: bytes) -> None:
    for value in data:
        sock.sendall(bytes((value,)))
        time.sleep(0.001)


def send_frame(sock: socket.socket, opcode: int, payload: bytes) -> None:
    header = bytes((opcode, (len(payload) >> 8) & 255, len(payload) & 255))
    send_fragmented(sock, header)
    if payload:
        sock.sendall(payload)


def exchange(sock: socket.socket, operation: int, key: int, data: bytes) -> bytes:
    key_payload = str(key).encode("ascii")
    send_frame(sock, operation, key_payload)
    for start in range(0, len(data), CHUNK_SIZE):
        send_frame(sock, OP_DATA, data[start:start + CHUNK_SIZE])
    send_frame(sock, OP_DATA, b"")

    result = bytearray()
    while True:
        opcode, high, low = recv_exact(sock, 3)
        length = (high << 8) | low
        if opcode == OP_ERROR and length == 0:
            raise AssertionError("server reported an error")
        if opcode != OP_DATA or length > CHUNK_SIZE:
            raise AssertionError(f"invalid response frame: opcode={opcode}, length={length}")
        if length == 0:
            return bytes(result)
        result.extend(recv_exact(sock, length))


def request(port: int, operation: int, key: int, data: bytes) -> bytes:
    with socket.create_connection(("127.0.0.1", port), timeout=5) as sock:
        sock.settimeout(10)
        return exchange(sock, operation, key, data)


def free_port() -> int:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def wait_for_connection(port: int, process: subprocess.Popen) -> socket.socket:
    deadline = time.time() + 10
    while time.time() < deadline:
        if process.poll() is not None:
            raise RuntimeError("server exited during startup")
        sock = socket.socket()
        sock.settimeout(10)
        try:
            sock.connect(("127.0.0.1", port))
            return sock
        except OSError:
            sock.close()
            time.sleep(0.05)
    raise TimeoutError("server did not start listening")


def run_client(program: Path, port: int, workdir: Path,
               operation: int, key: int, input_path: Path) -> str:
    menu_choice = "1" if operation == OP_ENCRYPT else "2"
    answer = f"{menu_choice}\n{key}\n{input_path}\n3\n"
    result = subprocess.run(
        [str(program), "127.0.0.1", str(port)],
        input=answer, text=True, capture_output=True, cwd=workdir, timeout=20,
    )
    if result.returncode != 0:
        raise AssertionError(f"client exited {result.returncode}: {result.stderr}\n{result.stdout}")
    return result.stdout


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--skip-build", action="store_true",
                        help="use the existing Linux server/client binaries")
    parser.add_argument("--port", type=int, default=0,
                        help="TCP port for this run; default chooses a free port")
    args = parser.parse_args()
    if not args.skip_build:
        subprocess.run(["make", "-C", str(TASK_DIR)], check=True)
    print("LE QUANG LOI - 20235767 | HW7 BAI 1 | TCP + poll()")
    if not SERVER.is_file() or not CLIENT.is_file():
        raise FileNotFoundError("Build did not create server and client")

    port = args.port or free_port()
    with tempfile.TemporaryDirectory(prefix="hw7_bai1_") as temporary:
        workdir = Path(temporary)
        server = subprocess.Popen(
            [str(SERVER), str(port)], cwd=workdir,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        )
        client_encrypt_log = ""
        client_decrypt_log = ""
        try:
            first = wait_for_connection(port, server)
            with first:
                sample = b"Le Quang Loi 20235767: Hello, Zebra! XYZ abc xyz.\n"
                encrypted = exchange(first, OP_ENCRYPT, 3, sample)
            assert encrypted == transformed(sample, 3)
            print("INPUT : " + sample.decode().rstrip())
            print("KEY   : 3")
            print("OUTPUT: " + encrypted.decode().rstrip())
            print("PASS: fragmented TCP headers and personalized Caesar encryption")

            assert request(port, OP_DECRYPT, 3, encrypted) == sample
            print("DECRYPTED: " + sample.decode().rstrip())
            print("PASS: Caesar decryption restores the original file")

            assert request(port, OP_ENCRYPT, 25, b"") == b""
            print("PASS: empty input file")

            binary = bytes((i * 37 + 13) & 255 for i in range(204800))
            assert request(port, OP_ENCRYPT, 11, binary) == transformed(binary, 11)
            print("PASS: binary file, 204800 bytes")
            with socket.create_connection(("127.0.0.1", port), timeout=5) as sock:
                data = binary[:65535]
                send_frame(sock, OP_ENCRYPT, b"3")
                send_frame(sock, OP_DATA, data)
                send_frame(sock, OP_DATA, b"")
                result = bytearray()
                while True:
                    opcode, high, low = recv_exact(sock, 3)
                    length = (high << 8) | low
                    assert opcode == OP_DATA
                    if length == 0:
                        break
                    result.extend(recv_exact(sock, length))
                assert bytes(result) == transformed(data, 3)
            print("PASS: full protocol payload, Length=65535")

            # A stalled upload must not block other clients in poll().
            with socket.create_connection(("127.0.0.1", port), timeout=5) as slow:
                slow.sendall(b"\x00")
                assert request(port, OP_ENCRYPT, 25, sample) == transformed(sample, 25)
            print("PASS: slow/incomplete client does not block another client")

            # Backpressure on one response must not block all POLLOUT events.
            with socket.create_connection(("127.0.0.1", port), timeout=5) as slow_reader:
                slow_reader.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)
                send_frame(slow_reader, OP_ENCRYPT, b"7")
                large = binary * 10
                for offset in range(0, len(large), CHUNK_SIZE):
                    send_frame(slow_reader, OP_DATA, large[offset:offset + CHUNK_SIZE])
                send_frame(slow_reader, OP_DATA, b"")
                assert request(port, OP_ENCRYPT, 0, sample) == sample
            print("PASS: slow response reader does not block another client")

            payloads = [
                (f"LeQuangLoi20235767 client {index}: Abc XYZ 0123456789\n".encode()
                 * (index + 20))
                for index in range(8)
            ]
            with ThreadPoolExecutor(max_workers=8) as pool:
                futures = [
                    pool.submit(request, port, OP_ENCRYPT, index, data)
                    for index, data in enumerate(payloads)
                ]
                for index, future in enumerate(futures):
                    assert future.result() == transformed(payloads[index], index)
            print("PASS: 8 simultaneous TCP clients through the poll() server")

            with socket.create_connection(("127.0.0.1", port), timeout=5) as sock:
                send_frame(sock, 9, b"")
                opcode, high, low = recv_exact(sock, 3)
                assert (opcode, high, low) == (OP_ERROR, 0, 0)
            print("PASS: invalid operation receives the protocol error frame")
            for key in (b"26", b"-1", b"xx"):
                with socket.create_connection(("127.0.0.1", port), timeout=5) as sock:
                    send_frame(sock, OP_ENCRYPT, key)
                    assert recv_exact(sock, 3) == b"\x03\x00\x00"
            print("PASS: out-of-range and malformed keys return Opcode=3, Length=0")

            input_path = workdir / "Le Quang Loi 20235767.txt"
            input_path.write_bytes(sample)
            client_encrypt_log = run_client(
                CLIENT, port, workdir, OP_ENCRYPT, 3, input_path
            )
            encrypted_path = workdir / "output" / (input_path.name + ".enc")
            assert encrypted_path.read_bytes() == transformed(sample, 3)
            client_decrypt_log = run_client(
                CLIENT, port, workdir, OP_DECRYPT, 3, encrypted_path
            )
            decrypted_path = workdir / "output" / (encrypted_path.name + ".dec")
            assert decrypted_path.read_bytes() == sample
            print("PASS: interactive client creates encrypted and decrypted output files")

            server_temp = workdir / "server_files"
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and list(server_temp.iterdir()):
                time.sleep(0.02)
            assert server_temp.is_dir() and not list(server_temp.iterdir())
            print("PASS: server removes per-request temporary files")
        finally:
            server.terminate()
            try:
                server_output, _ = server.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                server.kill()
                server_output, _ = server.communicate()
        print("\n--- CLIENT ENCRYPT ---")
        print(client_encrypt_log.rstrip())
        print("\n--- CLIENT DECRYPT ---")
        print(client_decrypt_log.rstrip())
        print("\n--- SERVER LOG ---")
        print(server_output.rstrip())


if __name__ == "__main__":
    main()