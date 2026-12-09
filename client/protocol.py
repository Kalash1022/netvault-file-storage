"""TCP client for the small NetVault teaching protocol (no certificate setup)."""
from __future__ import annotations
from pathlib import Path
import json
import os
import socket
import struct
import tempfile
import threading

HELLO, REGISTER, LOGIN, LOGOUT, LIST, MKDIR, DELETE, RENAME, PUT, DATA, COMMIT, ABORT, GET, END = range(1, 15)
RESPONSE = 0x8000
CHUNK = 65536
HEADER = struct.Struct("!4sHHQ")
MESSAGES = {
    1: "Dữ liệu không hợp lệ: tên 3–32 ký tự A-Z, a-z, 0-9, _ hoặc -; mật khẩu 8–128 byte.",
    2: "Chưa đăng nhập hoặc tên đăng nhập/mật khẩu không đúng.",
    3: "Không được truy cập đường dẫn này.",
    4: "Không tìm thấy file hoặc thư mục.",
    5: "Tên đã tồn tại hoặc thư mục chưa rỗng.",
    6: "Vượt giới hạn 100 MiB/file hoặc 2000 mục/thư mục.",
    7: "Server không thể hoàn tất thao tác.",
    8: "Kích thước file không khớp; file tạm đã bị loại bỏ.",
    9: "Hãy đợi lượt truyền hiện tại hoàn tất.",
}


class VaultError(Exception):
    def __init__(self, code, message=""):
        self.code = code
        super().__init__(MESSAGES.get(code, message or "Lỗi giao thức."))


def text_field(text):
    data = text.encode("utf-8")
    if b"\0" in data:
        raise ValueError("Tên không được chứa ký tự NUL.")
    return struct.pack("!I", len(data)) + data


class VaultClient:
    def __init__(self):
        self.sock = None
        self.username = ""
        self.info = {}
        self.lock = threading.RLock()

    @property
    def connected(self):
        return self.sock is not None

    def close(self):
        sock, self.sock = self.sock, None
        self.username = ""
        if sock:
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            sock.close()

    def connect(self, host="localhost", port=5550, *, timeout=10):
        self.close()
        try:
            self.sock = socket.create_connection((host, port), timeout=timeout)
            self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            self.sock.settimeout(30)
            self.info = self.request(HELLO)
            if self.info.get("protocol") != 2 or self.info.get("transport") != "tcp":
                raise ValueError("Cần server NetVault Simple (giao thức NVP2).")
        except Exception:
            self.close()
            raise
        return self.info

    def _exact(self, count):
        output = bytearray()
        try:
            while len(output) < count:
                if not self.sock:
                    raise ConnectionError("Kết nối đã đóng.")
                block = self.sock.recv(count - len(output))
                if not block:
                    raise ConnectionError("Server đã đóng kết nối; hãy đăng nhập lại.")
                output.extend(block)
        except (OSError, ConnectionError):
            self.close()
            raise
        return bytes(output)

    def _send(self, operation, payload=b""):
        if not self.sock:
            raise ConnectionError("Chưa kết nối server.")
        if len(payload) > 1048576:
            raise ValueError("Frame quá lớn.")
        try:
            self.sock.sendall(HEADER.pack(b"NVP2", operation, 0, len(payload)) + payload)
        except OSError:
            self.close()
            raise

    def _receive(self, expected=None):
        magic, operation, status, length = HEADER.unpack(self._exact(16))
        if magic != b"NVP2" or not operation & RESPONSE or length > 1048576:
            self.close()
            raise ValueError("Phản hồi server không hợp lệ.")
        operation &= ~RESPONSE
        data = self._exact(length)
        if expected is not None and operation != expected:
            self.close()
            raise ValueError("Phản hồi sai thứ tự.")
        if status:
            raise VaultError(status)
        return operation, data

    def request(self, operation, payload=b""):
        with self.lock:
            self._send(operation, payload)
            _, data = self._receive(operation)
            try:
                result = json.loads(data)
                if not isinstance(result, dict):
                    raise ValueError("Phản hồi phải là JSON object.")
                return result
            except (ValueError, UnicodeError):
                self.close()
                raise

    def register(self, username, password):
        return self.request(REGISTER, text_field(username) + text_field(password))

    def login(self, username, password):
        result = self.request(LOGIN, text_field(username) + text_field(password))
        self.username = username
        return result

    def logout(self):
        try:
            self.request(LOGOUT)
        finally:
            self.close()

    def list(self, path="/"):
        return self.request(LIST, text_field(path))

    def mkdir(self, path):
        return self.request(MKDIR, text_field(path))

    def delete(self, path):
        return self.request(DELETE, text_field(path))

    def rename(self, source, destination):
        return self.request(RENAME, text_field(source) + text_field(destination))

    def upload(self, local, remote, *, overwrite=False, progress=None):
        with self.lock, open(local, "rb") as file:
            size = os.fstat(file.fileno()).st_size
            if size > 104857600:
                raise VaultError(6)
            self.request(PUT, text_field(remote) + struct.pack("!Q", size) + bytes([bool(overwrite)]))
            sent = 0
            try:
                while block := file.read(CHUNK):
                    self.request(DATA, block)
                    sent += len(block)
                    if progress:
                        progress(sent, size)
                self.request(COMMIT)
            except Exception:
                if self.connected:
                    try:
                        self.request(ABORT)
                    except Exception:
                        self.close()
                raise
            return {"size": sent}

    def download(self, remote, local, *, overwrite=False, progress=None):
        local = Path(local)
        if local.exists() and not overwrite:
            raise FileExistsError(str(local))
        temporary = None
        with self.lock:
            metadata = self.request(GET, text_field(remote))
            size = metadata.get("size")
            if not isinstance(size, int) or not 0 <= size <= 104857600:
                self.close()
                raise ValueError("Kích thước không hợp lệ.")
            try:
                handle, temporary = tempfile.mkstemp(prefix=".netvault-", suffix=".part", dir=local.parent)
                count = 0
                with os.fdopen(handle, "wb") as file:
                    while True:
                        operation, data = self._receive()
                        if operation == END:
                            if count != size or json.loads(data).get("size") != size:
                                raise VaultError(8)
                            break
                        if operation != DATA or not data or len(data) > CHUNK or count + len(data) > size:
                            raise ValueError("Dữ liệu download không hợp lệ.")
                        file.write(data)
                        count += len(data)
                        if progress:
                            progress(count, size)
                    file.flush()
                    os.fsync(file.fileno())
                if overwrite:
                    os.replace(temporary, local)
                else:
                    os.link(temporary, local)
                    os.unlink(temporary)
                temporary = None
                return {"size": count}
            except Exception:
                self.close()
                raise
            finally:
                if temporary:
                    Path(temporary).unlink(missing_ok=True)
