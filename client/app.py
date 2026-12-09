"""A compact Tkinter file manager for the C TCP server."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
import argparse
import posixpath
import queue
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, simpledialog
from protocol import VaultClient

ROOT = Path(__file__).resolve().parents[1]


def human_size(size):
    return f"{size / 1048576:.1f} MB" if size >= 1048576 else f"{size:,} B"


class NetVaultApp(tk.Tk):
    def __init__(self, host="localhost", port=5550):
        super().__init__()
        self.title("NetVault Simple — Lưu trữ file")
        self.geometry("940x650")
        self.minsize(850, 600)
        self.client = VaultClient()
        self.host, self.port = tk.StringVar(value=host), tk.StringVar(value=str(port))
        self.username, self.password = tk.StringVar(), tk.StringVar()
        self.address, self.status = tk.StringVar(value="/"), tk.StringVar(value="Sẵn sàng")
        self.current, self.entries, self.controls = "/", {}, []
        self.busy, self.closing = False, False
        self.executor = ThreadPoolExecutor(max_workers=1)
        self.events = queue.Queue()
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure("TButton", padding=(10, 7))
        style.configure("TEntry", padding=7)
        style.configure("Treeview", rowheight=30, font=("Segoe UI", 10))
        style.configure("Treeview.Heading", font=("Segoe UI", 10, "bold"))
        self.protocol("WM_DELETE_WINDOW", self._quit)
        self._login_screen()
        self.after(70, self._poll)

    def _clear(self):
        for widget in self.winfo_children():
            widget.destroy()
        self.controls = []
        self.unbind("<Return>")

    def _button(self, parent, text, command):
        button = ttk.Button(parent, text=text, command=command)
        self.controls.append(button)
        return button

    def _login_screen(self):
        self._clear()
        panel = ttk.Frame(self, padding=30)
        panel.place(relx=.5, rely=.5, anchor="center", width=540)
        ttk.Label(panel, text="NETVAULT SIMPLE", font=("Segoe UI", 23, "bold")).pack(anchor="w", pady=(0, 5))
        ttk.Label(panel, text="Đăng nhập để mở thư mục riêng trên server.").pack(anchor="w", pady=(0, 20))
        for label, variable, hidden in (("Địa chỉ server", self.host, False), ("Cổng", self.port, False),
                                        ("Tên đăng nhập", self.username, False), ("Mật khẩu", self.password, True)):
            ttk.Label(panel, text=label).pack(anchor="w", pady=(5, 3))
            entry = ttk.Entry(panel, textvariable=variable, show="*" if hidden else "")
            entry.pack(fill="x", pady=(0, 4))
            self.controls.append(entry)
        buttons = ttk.Frame(panel)
        buttons.pack(fill="x", pady=(18, 10))
        self._button(buttons, "Đăng nhập", lambda: self._authenticate(False)).pack(side="left", fill="x", expand=True, padx=(0, 8))
        self._button(buttons, "Tạo tài khoản", self._register_dialog).pack(side="left", fill="x", expand=True)
        ttk.Label(panel, text="Tên: 3–32 ký tự. Mật khẩu: 8–128 byte.").pack(anchor="w")
        ttk.Label(panel, textvariable=self.status, wraplength=475).pack(anchor="w", pady=(12, 0))
        self.bind("<Return>", lambda event: self._authenticate(False) if not self.busy else None)

    def _register_dialog(self):
        if self.busy:
            return
        confirm = simpledialog.askstring("Tạo tài khoản", "Nhập lại mật khẩu:", show="*", parent=self)
        if confirm is None:
            return
        if confirm != self.password.get():
            messagebox.showerror("Mật khẩu", "Hai mật khẩu không khớp.")
        else:
            self._authenticate(True)

    def _authenticate(self, register):
        if self.busy:
            return
        host, user, password = self.host.get().strip(), self.username.get().strip(), self.password.get()
        try:
            port = int(self.port.get())
            if not host or not user or not password or not 1 <= port <= 65535:
                raise ValueError()
        except ValueError:
            messagebox.showerror("Đăng nhập", "Kiểm tra địa chỉ, cổng và thông tin tài khoản.")
            return

        def work():
            try:
                self.client.connect(host, port)
                if register:
                    self.client.register(user, password)
                self.client.login(user, password)
                return self.client.list("/")
            except Exception:
                self.client.close()
                raise

        def ready(listing):
            self.password.set("")
            self._files_screen()
            self._display(listing)
            self.status.set("Đã đăng nhập.")
        self._run("Đang kết nối…", work, ready)

    def _files_screen(self):
        self._clear()
        panel = ttk.Frame(self, padding=18)
        panel.pack(fill="both", expand=True)
        header = ttk.Frame(panel)
        header.pack(fill="x", pady=(0, 15))
        ttk.Label(header, text="Tệp của tôi", font=("Segoe UI", 22, "bold")).pack(side="left")
        self._button(header, "Đăng xuất", self._logout).pack(side="right")
        ttk.Label(header, text="Tài khoản: " + self.client.username).pack(side="right", padx=15)
        pathbar = ttk.Frame(panel)
        pathbar.pack(fill="x", pady=(0, 10))
        self._button(pathbar, "Lên một cấp", self._up).pack(side="left", padx=(0, 8))
        entry = ttk.Entry(pathbar, textvariable=self.address)
        entry.pack(side="left", fill="x", expand=True)
        entry.bind("<Return>", lambda event: self._refresh(self.address.get()))
        self.controls.append(entry)
        self._button(pathbar, "Làm mới", lambda: self._refresh(self.address.get())).pack(side="left", padx=(8, 0))
        buttons = ttk.Frame(panel)
        buttons.pack(fill="x", pady=(0, 12))
        for text, command in (("Tải lên", self._upload), ("Tải xuống", self._download), ("Tạo thư mục", self._mkdir),
                               ("Đổi tên / Di chuyển", self._rename), ("Xóa", self._delete)):
            self._button(buttons, text, command).pack(side="left", padx=(0, 7))
        table = ttk.Frame(panel)
        table.pack(fill="both", expand=True)
        self.tree = ttk.Treeview(table, columns=("name", "type", "size", "time"), show="headings", selectmode="browse", height=5)
        for key, title, width in (("name", "Tên", 300), ("type", "Loại", 95), ("size", "Dung lượng", 130), ("time", "Cập nhật", 170)):
            self.tree.heading(key, text=title, anchor="w")
            self.tree.column(key, width=width, minwidth=65, stretch=key == "name")
        self.tree.pack(side="left", fill="both", expand=True)
        scrollbar = ttk.Scrollbar(table, command=self.tree.yview)
        scrollbar.pack(side="right", fill="y")
        self.tree.configure(yscrollcommand=scrollbar.set)
        self.tree.bind("<Double-1>", self._open_selected)
        self.tree.bind("<Return>", self._open_selected)
        self.bar = ttk.Progressbar(panel, maximum=100)
        self.bar.pack(fill="x", pady=(12, 8))
        ttk.Label(panel, textvariable=self.status, wraplength=820).pack(anchor="w")

    def _display(self, listing):
        self.current = listing["path"]
        self.address.set(self.current)
        self.tree.delete(*self.tree.get_children())
        self.entries = {}
        for entry in sorted(listing["entries"], key=lambda e: (e["type"] != "dir", e["name"].casefold())):
            iid = self.tree.insert("", "end", values=(entry["name"], "Thư mục" if entry["type"] == "dir" else "File",
                       "—" if entry["type"] == "dir" else human_size(entry["size"]),
                       datetime.fromtimestamp(entry["modified"]).strftime("%d/%m/%Y %H:%M")))
            self.entries[iid] = entry
        self.status.set(f"{len(self.entries)} mục trong {self.current}")

    def _refresh(self, path=None):
        target = self.current if path is None else path
        self._run("Đang tải danh sách…", lambda: self.client.list(target), self._display)

    def _path(self, name):
        return posixpath.join(self.current, name)

    def _selected(self):
        selected = self.tree.selection()
        if not selected:
            messagebox.showinfo("Chọn mục", "Hãy chọn một file hoặc thư mục.")
            return None
        return self.entries[selected[0]]

    def _open_selected(self, event=None):
        if self.busy:
            return
        entry = self._selected()
        if entry and entry["type"] == "dir":
            self._refresh(self._path(entry["name"]))

    def _up(self):
        self._refresh(posixpath.dirname(self.current.rstrip("/")) or "/")

    def _mkdir(self):
        if self.busy:
            return
        name = simpledialog.askstring("Thư mục mới", "Tên thư mục:", parent=self)
        if name:
            if "/" in name or "\\" in name or name in (".", ".."):
                messagebox.showerror("Tên thư mục", "Chỉ nhập tên một thư mục.")
                return
            target = self._path(name)
            self._run("Đang tạo thư mục…", lambda: self.client.mkdir(target), lambda _: self._refresh())

    def _rename(self):
        if self.busy or not (entry := self._selected()):
            return
        new = simpledialog.askstring("Đổi tên / Di chuyển", "Tên mới hoặc đường dẫn đích:", initialvalue=entry["name"], parent=self)
        if new:
            old, target = self._path(entry["name"]), self._path(new)
            self._run("Đang đổi tên…", lambda: self.client.rename(old, target), lambda _: self._refresh())

    def _delete(self):
        if self.busy or not (entry := self._selected()):
            return
        if messagebox.askyesno("Xóa", f"Xóa “{entry['name']}”? Thư mục phải rỗng.", parent=self):
            target = self._path(entry["name"])
            self._run("Đang xóa…", lambda: self.client.delete(target), lambda _: self._refresh())

    def _progress(self, count, total):
        self.events.put(("progress", (count, total)))

    def _upload(self):
        if self.busy:
            return
        chosen = filedialog.askopenfilenames(title="Chọn file tải lên")
        files, names = [], {entry["name"] for entry in self.entries.values()}
        for filename in chosen:
            path = Path(filename)
            overwrite = False
            if path.name in names:
                overwrite = messagebox.askyesnocancel("Trùng tên", f"Ghi đè {path.name}?")
                if overwrite is None:
                    return
                if not overwrite:
                    continue
            files.append((path, self._path(path.name), overwrite))
        if files:
            def work():
                for local, remote, overwrite in files:
                    self.client.upload(local, remote, overwrite=overwrite, progress=self._progress)
            self._run("Đang tải lên…", work, lambda _: self._refresh())

    def _download(self):
        if self.busy or not (entry := self._selected()):
            return
        if entry["type"] != "file":
            messagebox.showinfo("Tải xuống", "Hãy chọn một file.")
            return
        filename = filedialog.asksaveasfilename(initialfile=entry["name"], confirmoverwrite=True)
        if filename:
            remote = self._path(entry["name"])
            self._run("Đang tải xuống…", lambda: self.client.download(remote, filename, overwrite=True, progress=self._progress),
                      lambda _: self.status.set("Đã lưu: " + filename))

    def _logout(self):
        self._run("Đang đăng xuất…", self.client.logout, lambda _: self._login_screen())

    def _run(self, label, function, success=None):
        if self.busy or self.closing:
            return
        self.busy = True
        self.status.set(label)
        for control in self.controls:
            control.configure(state="disabled")
        if hasattr(self, "bar") and self.bar.winfo_exists():
            self.bar["value"] = 0
        def work():
            try:
                self.events.put(("done", (True, function(), success)))
            except Exception as error:
                self.events.put(("done", (False, error, None)))
        self.executor.submit(work)

    def _poll(self):
        if self.closing:
            return
        try:
            while True:
                kind, data = self.events.get_nowait()
                if kind == "progress":
                    count, total = data
                    self.bar["value"] = 100 * count / total if total else 100
                else:
                    ok, result, callback = data
                    self.busy = False
                    for control in self.controls:
                        control.configure(state="normal")
                    if ok:
                        if callback:
                            callback(result)
                    else:
                        self.status.set(str(result))
                        if not self.client.connected:
                            self._login_screen()
                        messagebox.showerror("NetVault", str(result), parent=self)
        except queue.Empty:
            pass
        self.after(70, self._poll)

    def _quit(self):
        if self.busy and not messagebox.askyesno("Đóng", "Đang truyền dữ liệu. Dừng và đóng ứng dụng?"):
            return
        self.closing = True
        self.client.close()
        self.executor.shutdown(wait=False, cancel_futures=True)
        self.destroy()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="localhost")
    parser.add_argument("--port", type=int, default=5550)
    args = parser.parse_args()
    NetVaultApp(args.host, args.port).mainloop()
