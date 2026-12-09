#!/usr/bin/env python3
"""Real TLS/C-server integration checks. Windows: py tests/integration.py --wsl"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import hashlib
import json
import os
import re
import socket
import sqlite3
import ssl
import struct
import subprocess
import sys
import threading
import time
import traceback
import uuid

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "client"))
from protocol import (VaultClient, VaultError, TransferCancelled, text_field, HEADER,
                      HELLO, REGISTER, LOGIN, LIST, MKDIR, DELETE, RENAME, PUT,
                      DATA, COMMIT, GET, ABORT, RESPONSE)


def expect_error(code, function):
    try:
        function()
    except VaultError as error:
        assert error.code == code, (error.code, code, str(error))
    else:
        raise AssertionError(f"Expected server status {code}")


class Checks:
    def __init__(self, args):
        self.args = args
        self.folder = ROOT / "test-results" / ("run-" + uuid.uuid4().hex[:10])
        self.folder.mkdir(parents=True)
        (self.folder / "certs").mkdir()
        (self.folder / "run.sh").write_text('#!/bin/sh\necho TEST_PID=$$\nexec "$@"\n', encoding="utf-8", newline="\n")
        self.cert = self.folder / "certs" / "server.crt"
        self.password = "Demo2026!network"
        self.process = self.log_handle = None
        self.results = []
        self.clients = []
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            self.port = probe.getsockname()[1]

    def start(self):
        relative = self.folder.relative_to(ROOT).as_posix()
        options = ["--port", str(self.port), "--bind", "0.0.0.0", "--data", relative + "/data",
                   "--cert", relative + "/certs/server.crt", "--key", relative + "/certs/server.key"]
        server = Path(self.args.server).as_posix()
        if not Path(server).is_absolute() and not server.startswith("./"):
            server = "./" + server
        if self.args.wsl:
            cmd = ["wsl.exe", "-d", self.args.distro, "--cd", str(ROOT), "--exec", "sh", relative + "/run.sh", server] + options
        else:
            cmd = [server] + options
        self.log_handle = (self.folder / "server.log").open("ab")
        self.process = subprocess.Popen(cmd, cwd=ROOT, stdout=self.log_handle, stderr=subprocess.STDOUT)
        self.command = cmd
        for _ in range(160):
            if self.process.poll() is not None:
                raise RuntimeError((self.folder / "server.log").read_text(errors="replace"))
            if self.cert.exists():
                try:
                    client = self.connect()
                    client.close()
                    return
                except (OSError, ValueError):
                    pass
            time.sleep(.1)
        raise RuntimeError("C server was not reachable from the client within 16 seconds")

    def stop(self):
        for client in self.clients:
            client.close()
        self.clients.clear()
        if self.process and self.process.poll() is None:
            if self.args.wsl:
                text = (self.folder / "server.log").read_text(errors="replace")
                pids = re.findall(r"TEST_PID=(\d+)", text)
                if pids:
                    subprocess.run(["wsl.exe", "-d", self.args.distro, "--exec", "kill", "-TERM", pids[-1]],
                                   check=True, capture_output=True)
            else:
                self.process.terminate()
            try:
                self.process.wait(timeout=12)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait(timeout=5)
                raise RuntimeError("Server did not stop cleanly")
        if self.log_handle:
            self.log_handle.close()
            self.log_handle = None

    def connect(self, name=None):
        client = VaultClient()
        client.connect("localhost", self.port, self.cert)
        self.clients.append(client)
        if name:
            client.login(name, self.password)
        return client

    def check(self, name, function):
        start = time.monotonic()
        function()
        self.results.append({"test": name, "status": "PASS", "seconds": round(time.monotonic() - start, 3)})
        print("PASS: " + name, flush=True)

    def local(self, name, content):
        path = self.folder / name
        path.write_bytes(content)
        return path

    def put_payload(self, path, data, digest=None, size=None, overwrite=False):
        return text_field(path) + struct.pack("!Q", len(data) if size is None else size) + (digest or hashlib.sha256(data).digest()) + bytes([overwrite])

    def run(self):
        self.start()
        guest = self.connect()
        self.check("TLS handshake and protocol HELLO", lambda: self._hello(guest))
        self.check("Reject unauthenticated file operations", lambda: self._unauth(guest))
        self.check("Registration recovers an empty uncommitted home", self._orphan_home)
        self.check("Register two independent users", lambda: self._register(guest))
        self.check("Reject duplicate/invalid usernames and short passwords", lambda: self._bad_register(guest))
        self.check("Reject wrong password; close after five failed logins", self._bad_login)
        self.alice = self.connect("alice_demo")
        self.bob = self.connect("bob_demo")
        self.check("Login and empty private directories", lambda: self._empty())
        self.check("Nested folders, Unicode and JSON-safe filenames", self._folders)
        self.check("Text upload/download with SHA-256", self._text)
        self.check("Binary file crossing many frames", self._binary)
        self.check("Zero-byte file transfer", self._zero)
        self.check("Repeated directory listing retains all entries", self._repeat_list)
        self.check("No accidental overwrite; explicit overwrite works", self._overwrite)
        self.check("Rename and move file/folder without overwriting", self._rename)
        self.check("Only delete empty folders; file deletion works", self._delete)
        self.check("Account isolation and traversal rejection", self._isolation)
        self.check("Symbolic-link escape blocked at every path component", self._symlinks)
        self.check("Reject embedded NUL, malformed UTF-8 and backslashes", self._invalid_paths)
        self.check("Fragmented and coalesced application frames", self._framing)
        self.check("Oversized frame disconnects only that client", self._oversized_frame)
        self.check("100 MiB upload limit checked before allocation", self._file_limit)
        self.check("Incorrect SHA-256 and short upload never committed", self._integrity)
        self.check("Interrupted upload cleanup and existing file preservation", self._interruption)
        self.check("Upload cancel cleans staging and retains session", self._cancel_upload)
        self.check("Download cancel removes partial local file", self._cancel_download)
        self.check("Eight concurrent clients transfer distinct files", self._parallel)
        self.check("Concurrent non-overwrite commits produce one winner", self._race)
        self.check("Paused transfer does not block another session", self._paused)
        self.check("Moved upload parent is revalidated before commit", self._moved_parent)
        self.check("A second server cannot reuse active storage", self._storage_lock)
        self.check("TLS rejects an untrusted server certificate", self._untrusted)
        self.check("Logout removes access; another account has a clean session", self._logout)
        self.stop()
        self.check("SQLite stores salted password hashes, not passwords", self._database)
        self.start()
        self.alice = self.connect("alice_demo")
        self.check("Accounts and files persist after server restart", self._persisted)
        self.stop()

    def _hello(self, c):
        assert c.info["server"] == "NetVault" and c.info["tls"] and c.info["protocol"] == 1

    def _unauth(self, c):
        for op in (LIST, MKDIR, GET, DELETE):
            expect_error(2, lambda op=op: c.request(op, text_field("/")))

    def _register(self, c):
        c.register("alice_demo", self.password)
        c.register("bob_demo", self.password)

    def _orphan_home(self):
        (self.folder / "data" / "users" / "1").mkdir()
        # The next successful registration must recover this empty crash artifact.

    def _bad_register(self, c):
        expect_error(5, lambda: c.register("alice_demo", self.password))
        for user, password in (("../escape", self.password), ("x", self.password), ("bad'--", self.password), ("shortpass", "abc")):
            expect_error(1, lambda: c.register(user, password))

    def _bad_login(self):
        c = self.connect()
        for _ in range(5):
            expect_error(2, lambda: c.login("alice_demo", "WrongPass!"))
        try:
            c.list()
        except (ConnectionError, OSError):
            pass
        else:
            raise AssertionError("Expected connection to be closed")

    def _empty(self):
        assert not self.alice.list()["entries"] and not self.bob.list()["entries"]
        expect_error(3, lambda: self.alice.delete("/"))
        expect_error(3, lambda: self.alice.rename("/", "/newroot"))

    def _folders(self):
        self.alice.mkdir("/Tài liệu nhóm")
        self.alice.mkdir('/Tài liệu nhóm/Báo cáo "tuần 1"')
        names = [e["name"] for e in self.alice.list("/Tài liệu nhóm")["entries"]]
        assert 'Báo cáo "tuần 1"' in names
        expect_error(5, lambda: self.alice.mkdir("/Tài liệu nhóm"))

    def _text(self):
        self.text = "NetVault – nhóm lập trình mạng\nLeQuangLoi20235767\n".encode()
        source = self.local("input.txt", self.text)
        self.alice.upload(source, "/private.txt")
        result = self.alice.download("/private.txt", self.folder / "download.txt")
        assert result["sha256"] == hashlib.sha256(self.text).hexdigest()
        assert (self.folder / "download.txt").read_bytes() == self.text

    def _binary(self):
        self.binary = bytes(range(256)) * 4097
        source = self.local("binary.bin", self.binary)
        self.alice.upload(source, "/binary.bin")
        self.alice.download("/binary.bin", self.folder / "binary-out.bin")
        assert (self.folder / "binary-out.bin").read_bytes() == self.binary

    def _zero(self):
        self.alice.upload(self.local("empty.dat", b""), "/empty.dat")
        self.alice.download("/empty.dat", self.folder / "empty-out.dat")
        assert (self.folder / "empty-out.dat").stat().st_size == 0

    def _repeat_list(self):
        for _ in range(5):
            assert len(self.alice.list()["entries"]) == 4

    def _overwrite(self):
        expect_error(5, lambda: self.alice.upload(self.folder / "empty.dat", "/private.txt"))
        self.alice.upload(self.folder / "input.txt", "/replace.txt")
        self.alice.upload(self.folder / "empty.dat", "/replace.txt", overwrite=True)
        assert next(e for e in self.alice.list()["entries"] if e["name"] == "replace.txt")["size"] == 0

    def _rename(self):
        self.alice.rename("/replace.txt", "/renamed.txt")
        self.alice.rename("/renamed.txt", "/Tài liệu nhóm/moved.txt")
        self.alice.rename("/Tài liệu nhóm", "/Documents")
        assert "moved.txt" in [e["name"] for e in self.alice.list("/Documents")["entries"]]
        expect_error(5, lambda: self.alice.rename("/private.txt", "/binary.bin"))

    def _delete(self):
        expect_error(5, lambda: self.alice.delete("/Documents"))
        self.alice.delete("/Documents/moved.txt")
        self.alice.delete('/Documents/Báo cáo "tuần 1"')
        self.alice.delete("/Documents")
        expect_error(4, lambda: self.alice.delete("/missing.txt"))

    def _isolation(self):
        assert self.bob.list()["entries"] == []
        expect_error(4, lambda: self.bob.request(GET, text_field("/private.txt")))
        for path in ("/../1/private.txt", "../../1/private.txt", "/a/../../1/private.txt", "/../../accounts.sqlite3"):
            expect_error(3, lambda path=path: self.bob.list(path))
        assert self.alice.list("/a/../")["path"] == "/"

    def _symlinks(self):
        root = self.folder / "data" / "users" / "2"
        for name, target in (("portal", "../1"), ("filelink", "../1/private.txt")):
            if self.args.wsl:
                subprocess.run(["wsl.exe", "-d", self.args.distro, "--cd", str(ROOT), "--exec", "ln", "-s", "--", target,
                                (root / name).relative_to(ROOT).as_posix()], check=True, capture_output=True)
            else:
                os.symlink(target, root / name)
        expect_error(3, lambda: self.bob.list("/portal"))
        expect_error(3, lambda: self.bob.request(GET, text_field("/portal/private.txt")))
        expect_error(3, lambda: self.bob.request(GET, text_field("/filelink")))
        expect_error(3, lambda: self.bob.upload(self.folder / "input.txt", "/portal/attack.txt"))

    def _invalid_paths(self):
        for data in (b"/bad\0name", b"/\xff", b"/\xc0\xaf", b"C:\\Users\\Admin"):
            expect_error(3, lambda data=data: self.bob.request(LIST, struct.pack("!I", len(data)) + data))

    def _framing(self):
        c = self.connect()
        frame = HEADER.pack(b"NVP1", HELLO, 0, 0)
        for byte in frame:
            c.sock.sendall(bytes([byte]))
        assert json.loads(c._receive(HELLO)[1])["protocol"] == 1
        c.sock.sendall(frame + frame)
        for _ in range(2):
            assert c._receive(HELLO)[0] == HELLO

    def _oversized_frame(self):
        c = self.connect()
        c.sock.sendall(HEADER.pack(b"NVP1", HELLO, 0, 1048577))
        assert not c.sock.recv(1)
        c.close()
        assert self.alice.list()["entries"]

    def _file_limit(self):
        expect_error(6, lambda: self.alice.request(PUT, self.put_payload("/huge.bin", b"", size=104857601)))

    def _integrity(self):
        for path, declared_size, declared_hash, data in (("/bad-hash", 3, b"x" * 32, b"abc"), ("/short", 4, hashlib.sha256(b"abc").digest(), b"abc")):
            self.alice.request(PUT, self.put_payload(path, b"", declared_hash, declared_size))
            self.alice.request(DATA, data)
            expect_error(8, lambda: self.alice.request(COMMIT))
        assert not {"bad-hash", "short"} & {e["name"] for e in self.alice.list()["entries"]}

    def _interruption(self):
        c = self.connect("alice_demo")
        c.request(PUT, self.put_payload("/private.txt", b"NEW CONTENT", overwrite=True))
        c.request(DATA, b"NEW")
        c.close()
        for _ in range(40):
            if not list((self.folder / "data" / "transfers").glob("upload-*")):
                break
            time.sleep(.05)
        assert not list((self.folder / "data" / "transfers").glob("upload-*"))
        self.alice.download("/private.txt", self.folder / "still-original.txt")
        assert (self.folder / "still-original.txt").read_bytes() == self.text

    def _cancel_upload(self):
        event = threading.Event()
        try:
            self.alice.upload(self.folder / "binary.bin", "/cancel.bin", cancel=event,
                              progress=lambda n, total: event.set())
        except TransferCancelled:
            pass
        else:
            raise AssertionError("Transfer was not cancelled")
        assert "cancel.bin" not in [e["name"] for e in self.alice.list()["entries"]]

    def _cancel_download(self):
        c = self.connect("alice_demo")
        event = threading.Event()
        try:
            c.download("/binary.bin", self.folder / "cancel-out.bin", cancel=event,
                       progress=lambda n, total: event.set())
        except TransferCancelled:
            pass
        else:
            raise AssertionError("Transfer was not cancelled")
        assert not (self.folder / "cancel-out.bin").exists()
        assert not list(self.folder.glob(".netvault-*.part"))

    def _parallel(self):
        def job(index):
            c = self.connect("alice_demo")
            try:
                c.upload(self.folder / "input.txt", f"/parallel-{index}.txt")
                c.download(f"/parallel-{index}.txt", self.folder / f"parallel-{index}-out.txt")
                assert (self.folder / f"parallel-{index}-out.txt").read_bytes() == self.text
            finally:
                c.close()
        with ThreadPoolExecutor(max_workers=8) as pool:
            list(pool.map(job, range(8)))

    def _race(self):
        a, b = self.connect("alice_demo"), self.connect("alice_demo")
        for c in (a, b):
            c.request(PUT, self.put_payload("/winner.txt", b"winner"))
            c.request(DATA, b"winner")
        a.request(COMMIT)
        expect_error(5, lambda: b.request(COMMIT))
        a.close(); b.close()

    def _paused(self):
        c = self.connect("alice_demo")
        c.request(PUT, self.put_payload("/paused.txt", b"paused"))
        c.request(DATA, b"pa")
        assert self.alice.list()["entries"]
        c.request(ABORT)
        c.close()

    def _moved_parent(self):
        self.alice.mkdir("/moving")
        c = self.connect("alice_demo")
        c.request(PUT, self.put_payload("/moving/test.txt", b"test"))
        c.request(DATA, b"test")
        self.alice.rename("/moving", "/moved")
        expect_error(4, lambda: c.request(COMMIT))
        c.close()
        assert self.alice.list("/moved")["entries"] == []

    def _untrusted(self):
        raw = socket.create_connection(("localhost", self.port), timeout=5)
        try:
            context = ssl.create_default_context()
            context.wrap_socket(raw, server_hostname="localhost")
        except ssl.SSLCertVerificationError:
            pass
        else:
            raise AssertionError("Untrusted certificate was accepted")
        finally:
            raw.close()

    def _storage_lock(self):
        duplicate = subprocess.run(self.command, cwd=ROOT, capture_output=True, timeout=15)
        assert duplicate.returncode != 0
        assert b"Storage is already in use" in duplicate.stderr
        assert self.alice.list()["entries"]

    def _logout(self):
        self.bob.logout()
        c = self.connect()
        c.login("bob_demo", self.password)
        assert c.list()["entries"] == []
        c.request(4)
        expect_error(2, lambda: c.list())

    def _database(self):
        with sqlite3.connect(self.folder / "data" / "accounts.sqlite3") as db:
            rows = db.execute("SELECT username,salt,password_hash FROM users ORDER BY id").fetchall()
        db.close()  # A connection context manager commits; it does not close the connection.
        assert len(rows) == 2
        assert rows[0][1] != rows[1][1] and rows[0][2] != rows[1][2]
        for username, salt, digest in rows:
            assert digest == hashlib.pbkdf2_hmac("sha256", self.password.encode(), salt, 200000)
            assert self.password.encode() not in digest

    def _persisted(self):
        assert "private.txt" in [e["name"] for e in self.alice.list()["entries"]]
        self.alice.download("/private.txt", self.folder / "after-restart.txt")
        assert (self.folder / "after-restart.txt").read_bytes() == self.text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", default="bin/server")
    parser.add_argument("--wsl", action="store_true")
    parser.add_argument("--distro", default="docker-desktop")
    args = parser.parse_args()
    checks = Checks(args)
    error = None
    try:
        checks.run()
    except Exception:
        error = traceback.format_exc()
        print(error, file=sys.stderr)
    finally:
        checks.stop()
        report = {"project": "NetVault", "passed": len(checks.results), "failed": bool(error),
                  "checks": checks.results, "error": error, "run": str(checks.folder)}
        (checks.folder / "report.json").write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
        (ROOT / "test-results" / "latest.json").write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"{len(checks.results)} groups passed. Report: {checks.folder / 'report.json'}")
    return 1 if error else 0


if __name__ == "__main__":
    raise SystemExit(main())
