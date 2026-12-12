#!/usr/bin/env python3
"""HW8 Linux integration checks. python3 verify_hw8.py [--exercise 1|2]"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import socket
import struct
import subprocess
import threading
import time

ROOT = Path(__file__).resolve().parent
HW = ROOT / "HW8"
IDENTITY = "LE QUANG LOI - 20235767"
PERSONAL = "LeQuangLoi20235767"


def free_port(kind=socket.SOCK_STREAM):
    with socket.socket(socket.AF_INET, kind) as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def exact(sock, length):
    out = bytearray()
    while len(out) < length:
        piece = sock.recv(length - len(out))
        if not piece:
            raise AssertionError("Truncated TCP response")
        out.extend(piece)
    return bytes(out)


def tcp_query(sock, text):
    if isinstance(text, str):
        text = text.encode()
    sock.sendall(struct.pack("!H", len(text)) + text)
    status, dl, al = struct.unpack("!BHH", exact(sock, 5))
    assert status in (0, 1) and dl + al <= 4096
    digits, letters = exact(sock, dl), exact(sock, al)
    return status, digits, letters


def launch(task, port):
    return subprocess.Popen([str(task / "server"), str(port)], cwd=task,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)


def stop(process):
    process.terminate()
    try:
        output, _ = process.communicate(timeout=5)
    except subprocess.TimeoutExpired:
        process.kill()
        output, _ = process.communicate()
    return output


def wait_tcp(process, port):
    for _ in range(100):
        if process.poll() is not None:
            raise AssertionError(process.communicate()[0])
        try:
            return socket.create_connection(("127.0.0.1", port), timeout=4)
        except OSError:
            time.sleep(.03)
    raise AssertionError("TCP server did not start")


def run_tcp(port):
    task = HW / "Bai1"
    server = launch(task, port)
    cli = ""
    try:
        with wait_tcp(server, port) as sock:
            examples = [
                ("1ab23c", (0, b"123", b"abc")),
                ("123", (0, b"123", b"")),
                ("abc", (0, b"", b"abc")),
                ("123abc#", (1, b"", b"")),
                (PERSONAL, (0, b"20235767", b"LeQuangLoi")),
            ]
            for text, expected in examples:
                actual = tcp_query(sock, text)
                assert actual == expected, (text, actual)
                output = "Error" if actual[0] else " / ".join(x.decode() for x in actual[1:] if x)
                print(f"INPUT: {text} -> OUTPUT: {output}")
            print("PASS: all four PDF examples and personalized input")

            for text in (b"has space", b"abc\t1", b"abc\x001", "Lê1".encode()):
                assert tcp_query(sock, text) == (1, b"", b"")
            assert tcp_query(sock, "Ok123") == (0, b"123", b"Ok")
            print("PASS: invalid whitespace/NUL/UTF-8 bytes return Error; connection stays usable")

            data = ("a1B2" * 1024).encode()
            assert tcp_query(sock, data) == (0, b"12" * 1024, b"aB" * 1024)
            assert tcp_query(sock, b"9" * 4096) == (0, b"9" * 4096, b"")
            assert tcp_query(sock, b"Z" * 4096) == (0, b"", b"Z" * 4096)
            print("PASS: maximum 4096-byte mixed and single-type strings")

            frame = struct.pack("!H", 6) + b"a1b2c3"
            for value in frame:
                sock.sendall(bytes([value])); time.sleep(.002)
            assert struct.unpack("!BHH", exact(sock, 5)) == (0, 3, 3)
            assert exact(sock, 6) == b"123abc"
            print("PASS: request header/payload fragmented into individual bytes")

            sock.sendall(b"\x00\x02a1\x00\x02b2")
            for expected in (b"1a", b"2b"):
                assert exact(sock, 5) == b"\x00\x00\x01\x00\x01"
                assert exact(sock, 2) == expected
            print("PASS: multiple requests coalesced in one TCP send")

        with socket.create_connection(("127.0.0.1", port), timeout=4) as stalled:
            stalled.sendall(b"\x00")
            def job(index):
                with socket.create_connection(("127.0.0.1", port), timeout=4) as peer:
                    assert tcp_query(peer, f"Client{index}") == (0, str(index).encode(), b"Client")
            with ThreadPoolExecutor(max_workers=8) as pool:
                list(pool.map(job, range(8)))
        print("PASS: 8 clients finish while another stalls mid-header")

        with socket.create_connection(("127.0.0.1", port), timeout=4) as slow:
            slow.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)
            frame = struct.pack("!H", 4096) + b"x1" * 2048
            slow.sendall(frame * 200)
            with socket.create_connection(("127.0.0.1", port), timeout=4) as other:
                assert tcp_query(other, "z9") == (0, b"9", b"z")
        print("PASS: client that does not read responses does not block another client")

        with socket.create_connection(("127.0.0.1", port), timeout=4) as peer:
            peer.sendall(struct.pack("!H", 4097))
            assert exact(peer, 5) == b"\x01\x00\x00\x00\x00"
            assert peer.recv(1) == b""
        print("PASS: oversized wire length is rejected and closed")

        result = subprocess.run([str(task/"client"), "127.0.0.1", str(port)],
                                input="1ab23c\n123\nabc\n123abc#\n"+PERSONAL+"\n\n",
                                cwd=task, text=True, capture_output=True, timeout=10)
        assert result.returncode == 0, result.stderr
        cli = result.stdout
        assert "123\nabc" in cli and "Error" in cli and "LeQuangLoi" in cli
        print("PASS: real nonblocking/readv client repeats requests and exits on empty input")

        # A tiny test server deliberately splits the reply across the two readv buffers.
        with socket.socket() as fake:
            fake.bind(("127.0.0.1", 0)); fake.listen(1)
            fake_port = fake.getsockname()[1]
            errors = []
            def fragment_reply():
                try:
                    with fake.accept()[0] as peer:
                        peer.settimeout(4)
                        length = struct.unpack("!H", exact(peer, 2))[0]
                        exact(peer, length)
                        for byte in b"\x00\x00\x03\x00\x03123abc":
                            peer.sendall(bytes([byte])); time.sleep(.003)
                except Exception as error:
                    errors.append(error)
            thread = threading.Thread(target=fragment_reply)
            thread.start()
            result = subprocess.run([str(task/"client"), "127.0.0.1", str(fake_port)],
                                    input="a1b2c3\n\n", cwd=task, text=True,
                                    capture_output=True, timeout=10)
            thread.join(timeout=5)
            assert not errors and not thread.is_alive()
            assert result.returncode == 0 and "123\nabc" in result.stdout
        print("PASS: client handles response fragments crossing readv iovec boundaries")
    finally:
        output = stop(server)
    print("\n--- REAL CLIENT ---\n"+cli)
    print("--- REAL SERVER ---\n"+output)


def udp_query(port, data):
    if isinstance(data, str):
        data = data.encode()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.settimeout(8)
        sock.connect(("127.0.0.1", port))
        sock.send(data)
        return sock.recv(8192).decode()


def run_udp(port, fixture, live_dns):
    task = HW/"Bai2"
    server = launch(task, port)
    cli = ""
    try:
        for _ in range(100):
            if server.poll() is not None:
                raise AssertionError(server.communicate()[0])
            try:
                assert udp_query(port, "259.12.34.12") == "IP Address is invalid"
                break
            except (ConnectionRefusedError, socket.timeout):
                time.sleep(.03)
        else:
            raise AssertionError("UDP server did not start")
        print("PASS: invalid IPv4 259.12.34.12 matches the PDF")
        for query in ("1.2.3", "256.0.0.1", "127.0.0.999", "1..2.3", "0127.0.0.1"):
            assert udp_query(port, query) == "IP Address is invalid", query
        print("PASS: abbreviated/out-of-range IPv4 forms are rejected")

        forward = udp_query(port, "localhost")
        reverse = udp_query(port, "127.0.0.1")
        assert forward.startswith("Official IP: ") and "127.0.0.1" in forward
        assert reverse.startswith("Official name: ")
        print("INPUT: localhost -> "+forward.replace("\n", " / "))
        print("INPUT: 127.0.0.1 -> "+reverse.replace("\n", " / "))
        print("PASS: actual system forward/reverse resolution of localhost")

        for query in (b"", b"abc\x00def", b"a" * 254, b"bad name", b"-bad.test", b"bad..test"):
            assert udp_query(port, query) == "Not found information", query
        print("PASS: empty/oversized/NUL/malformed UDP queries are handled")

        def query_job(index):
            answer = udp_query(port, f"259.12.34.{index}")
            assert answer == "IP Address is invalid"
        with ThreadPoolExecutor(max_workers=8) as pool:
            list(pool.map(query_job, range(8)))
        print("PASS: burst of 8 UDP clients is drained despite coalesced SIGIO signals")

        for index in range(5):
            time.sleep(.05)
            assert udp_query(port, "localhost").startswith("Official IP:")
        print("PASS: repeated idle-to-active SIGIO wakeups")

        if fixture:
            # This .test name exists only in the isolated test root's /etc/hosts.
            query = PERSONAL.lower()+".test"
            response = udp_query(port, query)
            assert "203.0.113.76" in response and "203.0.113.77" in response
            assert "Alias IP:" in response
            print("TEST FIXTURE ONLY: "+query+" -> "+response.replace("\n", " / "))
            print("PASS: personalized hosts fixture and multiple unique IPv4 addresses")

        result = subprocess.run([str(task/"client"), "127.0.0.1", str(port)],
                                input="localhost\n127.0.0.1\n259.12.34.12\n\n",
                                cwd=task, text=True, capture_output=True, timeout=15)
        assert result.returncode == 0, result.stderr
        cli = result.stdout
        assert "Official IP:" in cli and "Official name:" in cli and "IP Address is invalid" in cli
        print("PASS: real connected UDP SIGIO client loops and exits on empty line")

        if live_dns:
            for query in ("google.com", PERSONAL.lower()+".invalid", "126.58.99.199"):
                answer = udp_query(port, query)
                print("LIVE DNS INPUT: "+query+"\nLIVE DNS OUTPUT: "+answer)
                if query.endswith(".invalid"):
                    assert answer == "Not found information"
                elif query == "google.com" and not answer.startswith("Official IP:"):
                    print("NOTE: current resolver did not return public Google IPv4 data.")
            print("PASS: real DNS queries complete; values recorded without hard-coded expected IPs")
    finally:
        output = stop(server)
    assert "SIGIO received" in output
    print("PASS: server actually received SIGIO notifications")
    print("\n--- REAL CLIENT ---\n"+cli)
    print("--- REAL SERVER ---\n"+output)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exercise", choices=("1","2"))
    parser.add_argument("--skip-build",action="store_true")
    parser.add_argument("--port",type=int)
    parser.add_argument("--fixture",action="store_true", help="test-only personalized /etc/hosts entries")
    parser.add_argument("--live-dns",action="store_true")
    args=parser.parse_args()
    print(IDENTITY+" | HW8 INTEGRATION CHECKS")
    for number in (("1","2") if not args.exercise else (args.exercise,)):
        if not args.skip_build:
            subprocess.run(["make","-C",str(HW/("Bai"+number))],check=True)
        print("\nHW8 BAI "+number)
        port=args.port or free_port(socket.SOCK_STREAM if number=="1" else socket.SOCK_DGRAM)
        if number=="1":
            run_tcp(port)
        else:
            run_udp(port,args.fixture,args.live_dns)


if __name__=="__main__":
    main()
