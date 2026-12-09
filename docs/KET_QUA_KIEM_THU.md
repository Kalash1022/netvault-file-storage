# Kiểm thử NetVault Simple

Ngày 09/12/2026: kiểm tra C server TCP chạy trong WSL và giao diện Tkinter trên Windows.

- 32 nhóm kiểm thử tích hợp: PASS.
- 10 thao tác trên giao diện thật: PASS.
- Binary Linux x86_64 được biên dịch tĩnh bằng TCC/musl; Makefile dùng GCC.
- Mỗi lần kiểm tra dùng kho dữ liệu/cổng riêng, không sửa dữ liệu mặc định hoặc bản TLS cũ.

## Server

| STT | Kiểm tra | Kết quả |
| --- | --- | --- |
| 1 | TCP connection and protocol HELLO | PASS |
| 2 | Reject unauthenticated file operations | PASS |
| 3 | Registration recovers an empty uncommitted home | PASS |
| 4 | Register two independent users | PASS |
| 5 | Reject duplicate/invalid usernames and short passwords | PASS |
| 6 | Reject wrong password; close after five failed logins | PASS |
| 7 | Login and empty private directories | PASS |
| 8 | Nested folders, Unicode and JSON-safe filenames | PASS |
| 9 | Text upload/download preserves exact bytes | PASS |
| 10 | Binary file crossing many frames | PASS |
| 11 | Zero-byte file transfer | PASS |
| 12 | Repeated directory listing retains all entries | PASS |
| 13 | No accidental overwrite; explicit overwrite works | PASS |
| 14 | Rename and move file/folder without overwriting | PASS |
| 15 | Only delete empty folders; file deletion works | PASS |
| 16 | Account isolation and traversal rejection | PASS |
| 17 | Symbolic-link escape blocked at every path component | PASS |
| 18 | Reject embedded NUL, malformed UTF-8 and backslashes | PASS |
| 19 | Fragmented and coalesced application frames | PASS |
| 20 | Oversized frame disconnects only that client | PASS |
| 21 | 100 MiB upload limit checked before allocation | PASS |
| 22 | Incorrect upload sizes never committed | PASS |
| 23 | Interrupted upload cleanup and existing file preservation | PASS |
| 24 | Eight concurrent clients transfer distinct files | PASS |
| 25 | Concurrent non-overwrite commits produce one winner | PASS |
| 26 | Paused transfer does not block another session | PASS |
| 27 | Moved upload parent is revalidated before commit | PASS |
| 28 | A second server cannot reuse active storage | PASS |
| 29 | Old protocol version is rejected without affecting other clients | PASS |
| 30 | Logout removes access; another account has a clean session | PASS |
| 31 | SQLite stores salted password hashes, not passwords | PASS |
| 32 | Accounts and files persist after server restart | PASS |

## Giao diện

Kiểm tra mở cửa sổ thật, gọi callback với dữ liệu hộp thoại được cung cấp tự động và trao đổi TCP thật với server C.

- PASS: Render login screen
- PASS: Register, login and render private file manager
- PASS: Create folder using GUI action
- PASS: Open folder from tree selection
- PASS: Upload two files, update progress and refresh table
- PASS: Rename selected file
- PASS: Download through GUI and verify original bytes
- PASS: Delete files with confirmation
- PASS: Navigate up and delete empty folder
- PASS: Logout and clear password field

## Chạy lại

```powershell
py tests/integration.py --wsl
py tests/gui_smoke.py --wsl
```

Xem [JSON server](ket_qua_server.json), [JSON GUI](ket_qua_gui.json), [ảnh đăng nhập](images/login.png) và [ảnh file](images/files.png).

SHA-256 của binary bin/server-simple để nhận diện bản được kiểm tra: 06c03e84e26530d0de2b893f392205a819860c05e8543ce7fb9da4af1b023877.
Hash này chỉ ghi nhận artifact kiểm thử, không phải chức năng SHA-256 trong giao thức truyền file.
Chưa kiểm tra trên hai máy vật lý hoặc đo tải lớn.
