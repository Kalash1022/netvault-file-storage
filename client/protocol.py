"""NetVault protocol client. The GUI and integration tests use the same wire API."""
from __future__ import annotations
from pathlib import Path
import hashlib
import json
import os
import socket
import ssl
import struct
import tempfile
import threading
from typing import Callable

HELLO, REGISTER, LOGIN, LOGOUT, LIST, MKDIR, DELETE, RENAME, PUT, DATA, COMMIT, ABORT, GET, END = range(1, 15)
RESPONSE = 0x8000
MAX_FRAME = 1024 * 1024
CHUNK = 65536
HEADER = struct.Struct("!4sHHQ")
MESSAGES = {
    1: "Dữ liệu không hợp lệ. Tên đăng nhập: 3–32 ký tự A-Z, a-z, 0-9, _ hoặc -. Mật khẩu: 8–128 byte.",
    2: "Chưa đăng nhập hoặc tên đăng nhập/mật khẩu không đúng.",
    3: "Không được truy cập đường dẫn này hoặc đường dẫn không hợp lệ.",
    4: "Không tìm thấy file hoặc thư mục. Hãy làm mới danh sách.",
    5: "Tên đã tồn tại, thư mục chưa rỗng hoặc phiên đã đăng nhập.",
    6: "Vượt giới hạn: 100 MiB/file hoặc 2000 mục/thư mục.",
    7: "Server không thể hoàn tất thao tác. Kiểm tra dung lượng và quyền lưu trữ.",
    8: "Kích thước hoặc SHA-256 không khớp. File tải lên đã bị loại bỏ.",
    9: "Hãy hoàn tất hoặc hủy lượt truyền file hiện tại.",
}


class VaultError(Exception):
    def __init__(self, code: int, message: str = ""):
        self.code = code
        super().__init__(MESSAGES.get(code, message or "Lỗi giao thức NetVault."))


class TransferCancelled(Exception):
    pass


def text_field(value: str) -> bytes:
    data = value.encode("utf-8")
    if b"\0" in data:
        raise ValueError("Tên và đường dẫn không được chứa ký tự NUL.")
    return struct.pack("!I", len(data)) + data


class VaultClient:
    def __init__(self):
        self.sock: ssl.SSLSocket | None = None
        self.username = ""
        self.info: dict = {}
        self.lock = threading.RLock()

    @property
    def connected(self):
        return self.sock is not None

    def close(self):
        # May be called by the GUI while a network operation is blocked.
        sock, self.sock = self.sock, None
        self.username = ""
        if sock:
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            sock.close()

    def connect(self, host: str, port: int, certificate: str | Path, *, timeout=10):
        with self.lock:
            self.close()
            context = ssl.create_default_context(cafile=str(certificate))
            context.minimum_version = ssl.TLSVersion.TLSv1_2
            raw = socket.create_connection((host, port), timeout=timeout)
            raw.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            try:
                self.sock = context.wrap_socket(raw, server_hostname=host)
                self.sock.settimeout(30)
                self.info = self.request(HELLO)
                if self.info.get("protocol") != 1 or not self.info.get("tls"):
                    raise ValueError("Server không hỗ trợ NetVault v1 qua TLS.")
            except Exception:
                raw.close()
                self.close()
                raise
            return self.info

    def _send(self, operation: int, payload: bytes = b""):
        if not self.sock:
            raise ConnectionError("Chưa kết nối tới server.")
        if len(payload) > MAX_FRAME:
            raise ValueError("Khung dữ liệu quá lớn.")
        try:
            self.sock.sendall(HEADER.pack(b"NVP1", operation, 0, len(payload)) + payload)
        except OSError:
            self.close()
            raise

    def _exact(self, count: int):
        out = bytearray()
        try:
            while len(out) < count:
                if not self.sock:
                    raise ConnectionError("Kết nối đã đóng.")
                part = self.sock.recv(count - len(out))
                if not part:
                    raise ConnectionError("Server đã đóng kết nối. Hãy đăng nhập lại.")
                out.extend(part)
        except (OSError, ConnectionError):
            self.close()
            raise
        return bytes(out)

    def _receive(self, expected: int | None = None):
        magic, operation, status, length = HEADER.unpack(self._exact(HEADER.size))
        if magic != b"NVP1" or not operation & RESPONSE or length > MAX_FRAME:
            self.close()
            raise ValueError("Phản hồi từ server không hợp lệ.")
        operation &= ~RESPONSE
        payload = self._exact(length)
        if expected is not None and operation != expected:
            self.close()
            raise ValueError("Sai thứ tự phản hồi từ server.")
        if status:
            raise VaultError(status)
        return operation, payload

    def request(self, operation: int, payload: bytes = b""):
        with self.lock:
            self._send(operation, payload)
            _, data = self._receive(operation)
            try:
                result = json.loads(data)
                if not isinstance(result, dict):
                    raise ValueError("Server trả dữ liệu không hợp lệ.")
                return result
            except (ValueError, UnicodeError):
                self.close()
                raise

    def register(self, username: str, password: str):
        return self.request(REGISTER, text_field(username) + text_field(password))

    def login(self, username: str, password: str):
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

    def upload(self, local: str | Path, remote: str, *, overwrite=False,
               progress: Callable[[int, int], None] | None = None,
               cancel: threading.Event | None = None):
        with self.lock, open(local, "rb") as file:
            size = os.fstat(file.fileno()).st_size
            if size > self.info.get("max_file_bytes", 104857600):
                raise VaultError(6)
            digest = hashlib.sha256()
            while block := file.read(CHUNK):
                if cancel and cancel.is_set():
                    raise TransferCancelled()
                digest.update(block)
            file.seek(0)
            self.request(PUT, text_field(remote) + struct.pack("!Q", size) + digest.digest() + bytes([bool(overwrite)]))
            sent = 0
            try:
                while block := file.read(CHUNK):
                    if cancel and cancel.is_set():
                        raise TransferCancelled()
                    self.request(DATA, block)
                    sent += len(block)
                    if progress:
                        progress(sent, size)
                if cancel and cancel.is_set():
                    raise TransferCancelled()
                self.request(COMMIT)
                if progress:
                    progress(size, size)
            except Exception:
                if self.connected:
                    try:
                        self.request(ABORT)
                    except Exception:
                        self.close()
                raise
            return {"size": sent, "sha256": digest.hexdigest()}

    def download(self, remote: str, local: str | Path, *, overwrite=False,
                 progress: Callable[[int, int], None] | None = None,
                 cancel: threading.Event | None = None):
        local = Path(local)
        if local.exists() and not overwrite:
            raise FileExistsError(str(local))
        temporary = None
        with self.lock:
            metadata = self.request(GET, text_field(remote))
            size = metadata["size"]
            if not isinstance(size, int) or not 0 <= size <= 104857600:
                self.close()
                raise ValueError("Kích thước download không hợp lệ.")
            try:
                handle, temporary = tempfile.mkstemp(prefix=".netvault-", suffix=".part", dir=local.parent)
                digest = hashlib.sha256()
                count = 0
                with os.fdopen(handle, "wb") as file:
                    while True:
                        if cancel and cancel.is_set():
                            raise TransferCancelled()
                        operation, data = self._receive()
                        if operation == END:
                            end = json.loads(data)
                            if count != size or end.get("size") != size or end.get("sha256") != digest.hexdigest():
                                raise VaultError(8)
                            break
                        if operation != DATA or not data or len(data) > CHUNK or count + len(data) > size:
                            raise ValueError("Luồng download không hợp lệ.")
                        file.write(data)
                        digest.update(data)
                        count += len(data)
                        if progress:
                            progress(count, size)
                    file.flush()
                    os.fsync(file.fileno())
                if local.exists() and not overwrite:
                    raise FileExistsError(str(local))
                if overwrite:
                    os.replace(temporary, local)
                else:
                    # Atomic no-overwrite publication, even if another process creates local meanwhile.
                    os.link(temporary, local)
                    os.unlink(temporary)
                temporary = None
                if progress:
                    progress(size, size)
                return {"size": size, "sha256": digest.hexdigest()}
            except Exception:
                # A download is a server-driven stream. Closing avoids leaving unread frames.
                self.close()
                raise
            finally:
                if temporary:
                    Path(temporary).unlink(missing_ok=True)
