"""Desktop file manager for the C NetVault server (Python standard library only)."""
from __future__ import annotations
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
from pathlib import Path
import argparse
import os
import posixpath
import queue
import ssl
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk
from protocol import VaultClient, VaultError, TransferCancelled

ROOT = Path(__file__).resolve().parents[1]
NAVY, BLUE, BG, TEXT, MUTED = "#12233e", "#2563eb", "#f3f6fb", "#172b4d", "#66758c"


def human_size(size):
    if size < 1024:
        return f"{size} B"
    if size < 1048576:
        return f"{size / 1024:.1f} KB"
    return f"{size / 1048576:.1f} MB"


class NetVaultApp(tk.Tk):
    def __init__(self, host="localhost", port=5500, certificate=None):
        super().__init__()
        self.title("NetVault • Lưu trữ file cá nhân")
        self.geometry("1160x800")
        self.minsize(1040, 740)
        self.configure(bg=BG)
        self.option_add("*Font", "{Segoe UI} 10")
        self.host = tk.StringVar(value=host)
        self.port = tk.StringVar(value=str(port))
        self.certificate = tk.StringVar(value=str(certificate or ROOT / "certs" / "server.crt"))
        self.username = tk.StringVar()
        self.password = tk.StringVar()
        self.confirm = tk.StringVar()
        self.status = tk.StringVar(value="Sẵn sàng kết nối")
        self.progress_text = tk.StringVar(value="")
        self.address = tk.StringVar(value="/")
        self.client = VaultClient()
        self.current = "/"
        self.entries = {}
        self.busy = False
        self.transfer = False
        self.closing = False
        self.controls = []
        self.events = queue.Queue()
        self.cancel = threading.Event()
        self.executor = ThreadPoolExecutor(max_workers=1, thread_name_prefix="netvault")
        self.protocol("WM_DELETE_WINDOW", self._quit)
        self._style()
        self._login_screen()
        self.after(70, self._poll)

    def _style(self):
        s = ttk.Style(self)
        s.theme_use("clam")
        s.configure("TFrame", background=BG)
        s.configure("Card.TFrame", background="white")
        s.configure("TLabel", background=BG, foreground=TEXT)
        s.configure("Card.TLabel", background="white", foreground=TEXT)
        s.configure("Muted.TLabel", foreground=MUTED, background=BG)
        s.configure("TEntry", padding=8, fieldbackground="white", bordercolor="#d8e0ec")
        s.configure("TButton", padding=(14, 9), background="white", foreground=TEXT, borderwidth=1)
        s.map("TButton", background=[("active", "#e8effa"), ("disabled", "#eef1f6")])
        s.configure("Primary.TButton", background=BLUE, foreground="white", borderwidth=0)
        s.map("Primary.TButton", background=[("active", "#1d4ed8"), ("disabled", "#9db8f0")], foreground=[("disabled", "white")])
        s.configure("Danger.TButton", foreground="#bd303b")
        s.configure("Treeview", background="white", fieldbackground="white", foreground=TEXT,
                    rowheight=35, borderwidth=0, font=("Segoe UI", 10))
        s.configure("Treeview.Heading", background="#edf2f9", foreground=MUTED,
                    font=("Segoe UI", 9, "bold"), padding=(10, 12), borderwidth=0)
        s.map("Treeview", background=[("selected", "#dce9ff")], foreground=[("selected", "#163e80")])
        s.configure("Horizontal.TProgressbar", background=BLUE, troughcolor="#e1e8f2", borderwidth=0)

    def _clear(self):
        for child in self.winfo_children():
            child.destroy()
        self.controls = []

    def _button(self, parent, text, command, primary=False, **kwargs):
        button = ttk.Button(parent, text=text, command=command,
                            style="Primary.TButton" if primary else "TButton", **kwargs)
        self.controls.append(button)
        return button

    def _login_screen(self):
        self._clear()
        self.bind("<Return>", lambda event: self._authenticate(False) if not self.busy else None)
        side = tk.Frame(self, bg=NAVY, width=365)
        side.pack(side="left", fill="y")
        side.pack_propagate(False)
        tk.Label(side, text="N  /  NETVAULT", bg=NAVY, fg="#9ec4ff", font=("Segoe UI", 12, "bold")).pack(anchor="w", padx=36, pady=(50, 70))
        tk.Label(side, text="Không gian riêng.\nKết nối mọi nơi.", justify="left", anchor="w", wraplength=290, bg=NAVY,
                 fg="white", font=("Segoe UI", 20, "bold")).pack(anchor="w", padx=36)
        tk.Label(side, text="Lưu trữ và quản lý tài liệu của bạn\nqua ứng dụng client/server.", justify="left", bg=NAVY,
                 fg="#b0bfd4", font=("Segoe UI", 11), pady=22).pack(anchor="w", padx=36)
        for text in ("01   Thư mục riêng theo tài khoản", "02   Tải lên và tải xuống", "03   Tạo, đổi tên và xóa"):
            tk.Label(side, text=text, bg=NAVY, fg="#d4e1f2", pady=10).pack(anchor="w", padx=36)
        tk.Label(side, text="ĐỒ ÁN LẬP TRÌNH MẠNG  ·  IT4062", bg=NAVY,
                 fg="#8b9db8", font=("Segoe UI", 8)).pack(side="bottom", anchor="w", padx=36, pady=35)
        area = ttk.Frame(self, padding=(48, 35))
        area.pack(side="left", fill="both", expand=True)
        ttk.Label(area, text="Chào mừng đến NetVault", font=("Segoe UI", 22, "bold")).pack(anchor="w", pady=(5, 5))
        ttk.Label(area, text="Kết nối server để mở kho lưu trữ cá nhân.", style="Muted.TLabel").pack(anchor="w", pady=(0, 22))
        card = ttk.Frame(area, style="Card.TFrame", padding=22)
        card.pack(fill="x")
        connection = ttk.Frame(card, style="Card.TFrame")
        connection.pack(fill="x")
        connection.columnconfigure(0, weight=1)
        ttk.Label(connection, text="Địa chỉ server", style="Card.TLabel").grid(row=0, column=0, sticky="w")
        ttk.Label(connection, text="Cổng", style="Card.TLabel").grid(row=0, column=1, sticky="w", padx=(12, 0))
        host = ttk.Entry(connection, textvariable=self.host)
        host.grid(row=1, column=0, sticky="ew", pady=(5, 15))
        port = ttk.Entry(connection, textvariable=self.port, width=8)
        port.grid(row=1, column=1, sticky="ew", padx=(12, 0), pady=(5, 15))
        self.controls.extend((host, port))
        for label, var, show in (("Tên đăng nhập", self.username, ""), ("Mật khẩu", self.password, "•")):
            ttk.Label(card, text=label, style="Card.TLabel").pack(anchor="w", pady=(6, 5))
            entry = ttk.Entry(card, textvariable=var, show=show)
            entry.pack(fill="x", pady=(0, 8))
            self.controls.append(entry)
            if var is self.username:
                entry.focus_set()
        ttk.Label(card, text="Tài khoản mới: tên 3–32 ký tự, mật khẩu từ 8 byte.",
                  style="Card.TLabel", foreground=MUTED, font=("Segoe UI", 9)).pack(anchor="w", pady=(3, 15))
        self._button(card, "Đăng nhập", lambda: self._authenticate(False), True).pack(fill="x", pady=(0, 8))
        self._button(card, "Tạo tài khoản mới", self._register_dialog).pack(fill="x")
        self._button(area, "Chọn chứng chỉ server…", self._choose_certificate).pack(anchor="w", pady=(15, 8))
        ttk.Label(area, text="Chứng chỉ phải được nhận từ server của nhóm.\nMáy này tự dùng certs/server.crt khi chạy server trước.",
                  style="Muted.TLabel", font=("Segoe UI", 9)).pack(anchor="w")
        ttk.Label(area, textvariable=self.status, style="Muted.TLabel", wraplength=470).pack(anchor="w", pady=14)

    def _choose_certificate(self):
        path = filedialog.askopenfilename(title="Chọn chứng chỉ công khai của server", filetypes=[("Certificate", "*.crt *.pem"), ("All files", "*")])
        if path:
            self.certificate.set(path)
            self.status.set("Đã chọn chứng chỉ: " + Path(path).name)

    def _register_dialog(self):
        if self.busy:
            return
        if not self.password.get():
            messagebox.showinfo("Tạo tài khoản", "Nhập tên đăng nhập và mật khẩu trong biểu mẫu, rồi chọn Tạo tài khoản mới.")
            return
        confirm = simpledialog.askstring("Xác nhận mật khẩu", "Nhập lại mật khẩu cho tài khoản mới:", show="•", parent=self)
        if confirm is None:
            return
        if confirm != self.password.get():
            messagebox.showerror("Không khớp", "Hai mật khẩu không khớp.")
            return
        self._authenticate(True)

    def _authenticate(self, register):
        if self.busy:
            return
        host, username, password = self.host.get().strip(), self.username.get().strip(), self.password.get()
        try:
            port = int(self.port.get())
            if not host or not 1 <= port <= 65535 or not username or not password:
                raise ValueError()
            certificate = Path(self.certificate.get())
            if not certificate.is_file():
                raise FileNotFoundError("Chưa có chứng chỉ. Hãy chạy CHAY_SERVER.cmd trước, hoặc chọn chứng chỉ được server cung cấp.")
            if register and not 8 <= len(password.encode("utf-8")) <= 128:
                raise ValueError("Mật khẩu cần từ 8 đến 128 byte UTF-8.")
        except FileNotFoundError as error:
            messagebox.showerror("Chứng chỉ", str(error))
            return
        except ValueError as error:
            messagebox.showerror("Thông tin đăng nhập", str(error) or "Kiểm tra địa chỉ, cổng, tên đăng nhập và mật khẩu.")
            return

        def work():
            try:
                self.client.connect(host, port, certificate)
                if register:
                    self.client.register(username, password)
                self.client.login(username, password)
                return self.client.list("/")
            except Exception:
                self.client.close()
                raise

        def ready(listing):
            self.password.set("")
            self.current = "/"
            self._files_screen()
            self._display(listing)
            self.status.set("Đã tạo tài khoản và đăng nhập." if register else "Đã đăng nhập. Chọn file hoặc thư mục để thao tác.")
        self._run("Đang tạo tài khoản…" if register else "Đang kết nối và đăng nhập…", work, ready)

    def _files_screen(self):
        self._clear()
        self.unbind("<Return>")
        sidebar = tk.Frame(self, bg=NAVY, width=230)
        sidebar.pack(side="left", fill="y")
        sidebar.pack_propagate(False)
        tk.Label(sidebar, text="N  /  NETVAULT", bg=NAVY, fg="white", font=("Segoe UI", 13, "bold")).pack(anchor="w", padx=25, pady=(32, 38))
        tk.Label(sidebar, text="KHO LƯU TRỮ", bg=NAVY, fg="#859dbd", font=("Segoe UI", 8, "bold")).pack(anchor="w", padx=25)
        tk.Label(sidebar, text="▸   Tệp của tôi", bg="#203d62", fg="white", anchor="w", padx=24, pady=14).pack(fill="x", pady=(12, 30))
        tk.Label(sidebar, text="TÀI KHOẢN", bg=NAVY, fg="#859dbd", font=("Segoe UI", 8, "bold")).pack(anchor="w", padx=25)
        tk.Label(sidebar, text=self.client.username, bg=NAVY, fg="white", font=("Segoe UI", 11, "bold"), wraplength=185, justify="left").pack(anchor="w", padx=25, pady=(10, 20))
        tk.Label(sidebar, text="●  Kết nối TLS\n" + self.host.get() + ":" + self.port.get(), bg=NAVY, fg="#b5d5cb", justify="left", wraplength=185).pack(anchor="w", padx=25)
        logout = tk.Button(sidebar, text="Đăng xuất", bg="#203d62", fg="white", relief="flat", pady=10, command=self._logout)
        logout.pack(side="bottom", fill="x", padx=22, pady=25)
        self.controls.append(logout)
        tk.Label(sidebar, text="Giới hạn 100 MiB / file\nMỗi tài khoản một thư mục riêng", bg=NAVY, fg="#859dbd", justify="left", wraplength=180, font=("Segoe UI", 8)).pack(side="bottom", anchor="w", padx=25, pady=10)
        area = ttk.Frame(self, padding=(28, 25))
        area.pack(side="left", fill="both", expand=True)
        ttk.Label(area, text="Tệp của tôi", font=("Segoe UI", 24, "bold")).pack(anchor="w")
        ttk.Label(area, text="Tài liệu được lưu trên server trong thư mục của tài khoản này.", style="Muted.TLabel").pack(anchor="w", pady=(5, 22))
        actions = ttk.Frame(area)
        actions.pack(fill="x", pady=(0, 15))
        for text, command, primary in (("↑ Tải lên", self._upload, True), ("↓ Tải xuống", self._download, False),
                                       ("+ Thư mục", self._mkdir, False), ("Đổi tên / Di chuyển", self._rename, False), ("Xóa", self._delete, False)):
            self._button(actions, text, command, primary).pack(side="left", padx=(0, 7))
        pathbar = ttk.Frame(area)
        pathbar.pack(fill="x", pady=(0, 12))
        self._button(pathbar, "↑", self._up).pack(side="left", padx=(0, 6))
        entry = ttk.Entry(pathbar, textvariable=self.address)
        entry.pack(side="left", fill="x", expand=True)
        entry.bind("<Return>", lambda event: self._refresh(self.address.get()))
        self.controls.append(entry)
        self._button(pathbar, "Làm mới", lambda: self._refresh(self.address.get())).pack(side="right", padx=(7, 0))
        table = ttk.Frame(area, style="Card.TFrame")
        table.pack(fill="both", expand=True)
        self.tree = ttk.Treeview(table, columns=("name", "type", "size", "modified"), show="headings", selectmode="browse", height=6)
        for key, title, width in (("name", "TÊN", 320), ("type", "LOẠI", 95), ("size", "DUNG LƯỢNG", 135), ("modified", "CẬP NHẬT", 170)):
            self.tree.heading(key, text=title, anchor="w")
            self.tree.column(key, width=width, minwidth=70, stretch=key == "name", anchor="w")
        scroll = ttk.Scrollbar(table, orient="vertical", command=self.tree.yview)
        self.tree.configure(yscrollcommand=scroll.set)
        self.tree.pack(side="left", fill="both", expand=True)
        scroll.pack(side="right", fill="y")
        self.tree.tag_configure("dir", foreground=BLUE, font=("Segoe UI", 10, "bold"))
        self.tree.bind("<Double-1>", self._open_selected)
        self.tree.bind("<Return>", self._open_selected)
        self.tree.bind("<Delete>", lambda event: self._delete())
        self.count_label = ttk.Label(area, text="", style="Muted.TLabel")
        self.count_label.pack(anchor="w", pady=(10, 5))
        footer = ttk.Frame(area)
        footer.pack(fill="x", pady=(8, 0))
        self.bar = ttk.Progressbar(footer, mode="determinate", maximum=100, length=140)
        self.bar.pack(side="left", padx=(0, 12))
        ttk.Label(footer, textvariable=self.progress_text, style="Muted.TLabel").pack(side="left")
        self.cancel_button = ttk.Button(footer, text="Hủy truyền", command=self.cancel.set, state="disabled")
        self.cancel_button.pack(side="right")
        ttk.Label(area, textvariable=self.status, style="Muted.TLabel", wraplength=760).pack(anchor="w", pady=(9, 0))

    def _display(self, listing):
        self.current = listing["path"]
        self.address.set(self.current)
        self.tree.delete(*self.tree.get_children())
        self.entries = {}
        for entry in sorted(listing["entries"], key=lambda e: (e["type"] != "dir", e["name"].casefold())):
            modified = datetime.fromtimestamp(entry["modified"]).strftime("%d/%m/%Y %H:%M")
            values = (entry["name"], "Thư mục" if entry["type"] == "dir" else "File",
                      "—" if entry["type"] == "dir" else human_size(entry["size"]), modified)
            iid = self.tree.insert("", "end", values=values, tags=(entry["type"],))
            self.entries[iid] = entry
        self.count_label.configure(text=f"{len(self.entries)} mục" + ("  ·  Thư mục đang trống" if not self.entries else ""))

    def _refresh(self, path=None):
        if not self.busy:
            target = path if path is not None else self.current
            self._run("Đang tải danh sách…", lambda: self.client.list(target), self._display)

    def _path(self, name):
        return posixpath.join(self.current, name)

    def _selected(self):
        selection = self.tree.selection()
        if not selection:
            messagebox.showinfo("Chọn mục", "Hãy chọn một file hoặc thư mục trong danh sách.")
            return None
        return self.entries.get(selection[0])

    def _open_selected(self, event=None):
        if self.busy:
            return
        selection = self.tree.selection()
        if not selection:
            return
        entry = self.entries[selection[0]]
        if entry["type"] == "dir":
            self._refresh(self._path(entry["name"]))
        else:
            self._download()

    def _up(self):
        self._refresh(posixpath.dirname(self.current.rstrip("/")) or "/")

    def _changed(self, message):
        def done(_):
            self._refresh()
            self.status.set(message)
        return done

    def _mkdir(self):
        if self.busy:
            return
        name = simpledialog.askstring("Thư mục mới", "Tên thư mục:", parent=self)
        if name:
            if "/" in name or "\\" in name or name in (".", ".."):
                messagebox.showerror("Tên không hợp lệ", "Nhập tên một thư mục, không nhập đường dẫn.")
                return
            target = self._path(name)
            self._run("Đang tạo thư mục…", lambda: self.client.mkdir(target), self._changed("Đã tạo thư mục."))

    def _rename(self):
        if self.busy or not (entry := self._selected()):
            return
        old = self._path(entry["name"])
        new = simpledialog.askstring("Đổi tên / Di chuyển", "Tên mới hoặc đường dẫn đích trong thư mục tài khoản:", initialvalue=entry["name"], parent=self)
        if new:
            target = self._path(new)
            self._run("Đang đổi tên…", lambda: self.client.rename(old, target), self._changed("Đã đổi tên / di chuyển."))

    def _delete(self):
        if self.busy or not (entry := self._selected()):
            return
        if messagebox.askyesno("Xóa mục", f"Xóa “{entry['name']}”?\nThư mục chỉ xóa được khi rỗng.", parent=self):
            target = self._path(entry["name"])
            self._run("Đang xóa…", lambda: self.client.delete(target), self._changed("Đã xóa mục."))

    def _progress(self, current, total):
        self.events.put(("progress", (current, total)))

    def _upload(self):
        if self.busy:
            return
        chosen = filedialog.askopenfilenames(title="Chọn file tải lên")
        if not chosen:
            return
        names = {entry["name"] for entry in self.entries.values()}
        files = []
        try:
            for filename in chosen:
                path = Path(filename)
                overwrite = False
                if path.name in names:
                    overwrite = messagebox.askyesnocancel("File đã tồn tại", f"Ghi đè “{path.name}” trên server?")
                    if overwrite is None:
                        return
                    if not overwrite:
                        continue
                size = path.stat().st_size
                if size > 104857600:
                    raise VaultError(6)
                files.append((path, self._path(path.name), overwrite, size))
        except (OSError, VaultError) as error:
            messagebox.showerror("Không thể tải lên", str(error))
            return
        if not files:
            return
        total = sum(item[3] for item in files)

        def work():
            completed = 0
            for path, remote, overwrite, size in files:
                self.client.upload(path, remote, overwrite=overwrite, cancel=self.cancel,
                                   progress=lambda n, length, base=completed: self._progress(base + n, total))
                completed += size
            return len(files)
        self._run("Đang tải lên và kiểm tra SHA-256…", work,
                  lambda count: self._changed(f"Đã tải lên {count} file, SHA-256 khớp.")(count), transfer=True)

    def _download(self):
        if self.busy or not (entry := self._selected()):
            return
        if entry["type"] != "file":
            messagebox.showinfo("Tải xuống", "Hãy chọn một file. Để xem thư mục, nhấp đúp vào thư mục đó.")
            return
        filename = filedialog.asksaveasfilename(title="Lưu file tải xuống", initialfile=entry["name"], confirmoverwrite=True)
        if filename:
            remote = self._path(entry["name"])
            self._run("Đang tải xuống và kiểm tra SHA-256…",
                      lambda: self.client.download(remote, filename, overwrite=True, progress=self._progress, cancel=self.cancel),
                      lambda result: self.status.set("Đã lưu: " + filename + " · SHA-256 khớp."), transfer=True)

    def _logout(self):
        if not self.busy:
            self._run("Đang đăng xuất…", self.client.logout, lambda _: self._logged_out("Đã đăng xuất."))

    def _logged_out(self, text):
        self.password.set("")
        self.status.set(text)
        self._login_screen()

    def _set_busy(self, busy):
        self.busy = busy
        for control in self.controls:
            try:
                control.configure(state="disabled" if busy else "normal")
            except tk.TclError:
                pass
        if hasattr(self, "cancel_button"):
            try:
                self.cancel_button.configure(state="normal" if busy and self.transfer else "disabled")
            except tk.TclError:
                pass

    def _run(self, label, function, success=None, transfer=False):
        if self.busy or self.closing:
            return
        self.transfer = transfer
        self.cancel.clear()
        self.progress_text.set("")
        if hasattr(self, "bar"):
            try:
                self.bar["value"] = 0
            except tk.TclError:
                pass
        self.status.set(label)
        self._set_busy(True)

        def work():
            try:
                self.events.put(("complete", (True, function(), success)))
            except Exception as error:
                self.events.put(("complete", (False, error, None)))
        self.executor.submit(work)

    def _poll(self):
        if self.closing:
            return
        try:
            while True:
                kind, data = self.events.get_nowait()
                if kind == "progress":
                    current, total = data
                    self.bar["value"] = 100 * current / total if total else 100
                    self.progress_text.set(f"{human_size(current)} / {human_size(total)}")
                else:
                    ok, result, callback = data
                    self._set_busy(False)
                    if ok:
                        if callback:
                            callback(result)
                    else:
                        self._error(result)
        except queue.Empty:
            pass
        self.after(70, self._poll)

    def _error(self, error):
        if isinstance(error, TransferCancelled):
            text = "Đã hủy truyền file."
        elif isinstance(error, ssl.SSLCertVerificationError):
            text = "Chứng chỉ không khớp server hoặc địa chỉ kết nối. Chọn đúng file .crt và địa chỉ có trong chứng chỉ."
        elif isinstance(error, (ConnectionError, OSError)) and not isinstance(error, FileNotFoundError):
            text = "Lỗi kết nối hoặc file: " + str(error) + "\nKiểm tra server, địa chỉ và cổng."
        else:
            text = str(error)
        self.status.set(text)
        if not self.client.connected and hasattr(self, "tree"):
            self._logged_out(text + " Hãy đăng nhập lại.")
        if not isinstance(error, TransferCancelled):
            messagebox.showerror("NetVault", text, parent=self)

    def _quit(self):
        if self.busy and not messagebox.askyesno("Đóng ứng dụng", "Tác vụ đang chạy. Dừng tác vụ và đóng ứng dụng?"):
            return
        self.closing = True
        self.cancel.set()
        self.client.close()
        self.executor.shutdown(wait=False, cancel_futures=True)
        self.destroy()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="localhost")
    parser.add_argument("--port", type=int, default=5500)
    parser.add_argument("--cert", type=Path)
    args = parser.parse_args()
    NetVaultApp(args.host, args.port, args.cert).mainloop()


if __name__ == "__main__":
    main()
