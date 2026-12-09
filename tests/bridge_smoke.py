"""Test the optional Windows relay with real TLS traffic and binary file transfer."""
import argparse
import hashlib
import socket
import subprocess
import sys
import time
from integration import Checks, ROOT
from protocol import VaultClient


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wsl", action="store_true")
    parser.add_argument("--distro", default="docker-desktop")
    parser.add_argument("--server", default="bin/server")
    checks = Checks(parser.parse_args())
    relay = None
    client = VaultClient()
    try:
        checks.start()
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        relay = subprocess.Popen([sys.executable, str(ROOT / "scripts" / "lan_bridge.py"),
                                  "--listen-host", "127.0.0.1", "--listen-port", str(port),
                                  "--target-port", str(checks.port)], stdout=subprocess.DEVNULL)
        for _ in range(60):
            try:
                client.connect("localhost", port, checks.cert)
                break
            except OSError:
                time.sleep(.1)
        else:
            raise AssertionError("Relay did not start")
        client.register("relay_demo", checks.password)
        client.login("relay_demo", checks.password)
        data = bytes(range(256)) * 1024
        source = checks.local("relay-input.bin", data)
        destination = checks.folder / "relay-output.bin"
        client.upload(source, "/relay.bin")
        result = client.download("/relay.bin", destination)
        assert destination.read_bytes() == data
        assert result["sha256"] == hashlib.sha256(data).hexdigest()
        print("PASS: end-to-end verified TLS and binary upload/download through the TCP relay")
    finally:
        client.close()
        if relay:
            relay.terminate()
            relay.wait(timeout=8)
        checks.stop()


if __name__ == "__main__":
    main()
