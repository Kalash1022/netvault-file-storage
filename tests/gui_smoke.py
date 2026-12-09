"""Drive the actual desktop GUI against a real C server; capture real Windows screenshots."""
from pathlib import Path
import argparse
import ctypes
from ctypes import wintypes
import json
import struct
import sys
import time
import zlib
from unittest.mock import patch
from integration import Checks, ROOT

sys.path.insert(0, str(ROOT / "client"))
from app import NetVaultApp


def capture(app, path):
    if sys.platform != "win32":
        return
    user, gdi = ctypes.windll.user32, ctypes.windll.gdi32
    user.GetAncestor.argtypes = [wintypes.HWND, wintypes.UINT]
    user.GetAncestor.restype = wintypes.HWND
    user.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    user.GetDC.argtypes = [wintypes.HWND]
    user.GetDC.restype = wintypes.HDC
    user.ReleaseDC.argtypes = [wintypes.HWND, wintypes.HDC]
    user.PrintWindow.argtypes = [wintypes.HWND, wintypes.HDC, wintypes.UINT]
    gdi.CreateCompatibleDC.argtypes = [wintypes.HDC]
    gdi.CreateCompatibleDC.restype = wintypes.HDC
    gdi.CreateCompatibleBitmap.argtypes = [wintypes.HDC, ctypes.c_int, ctypes.c_int]
    gdi.CreateCompatibleBitmap.restype = wintypes.HBITMAP
    gdi.SelectObject.argtypes = [wintypes.HDC, wintypes.HGDIOBJ]
    gdi.SelectObject.restype = wintypes.HGDIOBJ
    gdi.GetDIBits.argtypes = [wintypes.HDC, wintypes.HBITMAP, wintypes.UINT, wintypes.UINT,
                            ctypes.c_void_p, ctypes.c_void_p, wintypes.UINT]
    gdi.DeleteObject.argtypes = [wintypes.HGDIOBJ]
    gdi.DeleteDC.argtypes = [wintypes.HDC]
    app.update()
    hwnd = user.GetAncestor(app.winfo_id(), 2)
    rect = wintypes.RECT()
    assert user.GetWindowRect(hwnd, ctypes.byref(rect))
    width, height = rect.right - rect.left, rect.bottom - rect.top
    screen = user.GetDC(hwnd)
    dc = gdi.CreateCompatibleDC(screen)
    bitmap = gdi.CreateCompatibleBitmap(screen, width, height)
    old = gdi.SelectObject(dc, bitmap)
    try:
        assert user.PrintWindow(hwnd, dc, 2)
        gdi.SelectObject(dc, old)
        info = struct.pack("<IiiHHIIiiII", 40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
        info_buffer = ctypes.create_string_buffer(info)
        pixels = ctypes.create_string_buffer(width * height * 4)
        assert gdi.GetDIBits(dc, bitmap, 0, height, pixels, info_buffer, 0) == height
        bgra = pixels.raw
        rgb = bytearray(width * height * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = bgra[2::4], bgra[1::4], bgra[0::4]
        rows = b"".join(b"\0" + rgb[y * width * 3:(y + 1) * width * 3] for y in range(height))

        def chunk(kind, data):
            return struct.pack("!I", len(data)) + kind + data + struct.pack("!I", zlib.crc32(kind + data) & 0xffffffff)
        png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack("!IIBBBBB", width, height, 8, 2, 0, 0, 0))
        png += chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(png)
    finally:
        gdi.DeleteObject(bitmap)
        gdi.DeleteDC(dc)
        user.ReleaseDC(hwnd, screen)


def wait(app, condition, seconds=35):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        app.update()
        if not app.busy and condition():
            return
        time.sleep(.02)
    raise AssertionError("GUI operation timed out: " + app.status.get())


def select(app, name):
    iid = next(key for key, entry in app.entries.items() if entry["name"] == name)
    app.tree.selection_set(iid)
    app.tree.focus(iid)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wsl", action="store_true")
    parser.add_argument("--distro", default="docker-desktop")
    parser.add_argument("--server", default="bin/server")
    args = parser.parse_args()
    if sys.platform == "win32":
        ctypes.windll.user32.SetProcessDPIAware()
    checks = Checks(args)
    app = None
    errors, passed = [], []

    def success(name):
        assert not errors, errors
        passed.append(name)
        print("PASS GUI: " + name, flush=True)

    try:
        checks.start()
        app = NetVaultApp(port=checks.port, certificate=checks.cert)
        app.update()
        capture(app, ROOT / "docs" / "images" / "login.png")
        success("Render login screen")
        with patch("app.messagebox.showerror", side_effect=lambda *a, **kw: errors.append(a)):
            app.username.set("gui_demo")
            app.password.set(checks.password)
            app._authenticate(True)
            wait(app, lambda: hasattr(app, "tree") and app.client.username == "gui_demo")
            success("Register, login and render private file manager")
            with patch("app.simpledialog.askstring", return_value="BaoCao"):
                app._mkdir()
                wait(app, lambda: "BaoCao" in [e["name"] for e in app.entries.values()])
            success("Create folder using GUI action")
            select(app, "BaoCao")
            app._open_selected()
            wait(app, lambda: app.current == "/BaoCao")
            success("Open folder from tree selection")
            sample = ROOT / "samples" / "note_demo.txt"
            binary = checks.local("sample.bin", bytes(range(256)) * 1024)
            with patch("app.filedialog.askopenfilenames", return_value=(str(sample), str(binary))):
                app._upload()
                wait(app, lambda: len(app.entries) == 2)
            success("Upload two files, update progress and refresh table")
            select(app, "note_demo.txt")
            with patch("app.simpledialog.askstring", return_value="Bao_cao_demo.txt"):
                app._rename()
                wait(app, lambda: "Bao_cao_demo.txt" in [e["name"] for e in app.entries.values()])
            success("Rename selected file")
            select(app, "Bao_cao_demo.txt")
            destination = checks.folder / "gui-downloaded.txt"
            with patch("app.filedialog.asksaveasfilename", return_value=str(destination)):
                app._download()
                wait(app, lambda: destination.exists())
            assert destination.read_bytes() == sample.read_bytes()
            success("Download through GUI and verify original bytes")
            capture(app, ROOT / "docs" / "images" / "files.png")
            with patch("app.messagebox.askyesno", return_value=True):
                for name in ("Bao_cao_demo.txt", "sample.bin"):
                    select(app, name)
                    before = len(app.entries)
                    app._delete()
                    wait(app, lambda before=before: len(app.entries) == before - 1)
                success("Delete files with confirmation")
                app._up()
                wait(app, lambda: app.current == "/")
                select(app, "BaoCao")
                app._delete()
                wait(app, lambda: not app.entries)
                success("Navigate up and delete empty folder")
            app._logout()
            wait(app, lambda: not app.client.connected)
            assert app.password.get() == ""
            success("Logout and clear password field")
    finally:
        if app:
            app.closing = True
            app.cancel.set()
            app.client.close()
            app.executor.shutdown(wait=False, cancel_futures=True)
            app.destroy()
        checks.stop()
        (ROOT / "test-results" / "gui.json").write_text(json.dumps({"passed": passed, "errors": errors}, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"{len(passed)} GUI actions passed; real screenshots saved in docs/images.")


if __name__ == "__main__":
    main()
