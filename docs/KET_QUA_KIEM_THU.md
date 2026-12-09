# Kết quả kiểm thử NetVault

Ngày kiểm tra: **09/12/2026**. Các kết quả dưới đây thu từ chạy phần mềm thực tế trên máy hiện tại.

- Server: C, binary Linux x86_64 tĩnh, TCC 0.9.28rc + musl, OpenSSL 3.5.10, SQLite 3.53.4; chạy trong WSL docker-desktop.
- Client: Python 3.11.9/Tkinter 8.6 trên Windows, kết nối TLS tới server C.
- **34/34 nhóm kiểm thử tích hợp đạt.**
- **10/10 thao tác GUI đạt.**
- Kiểm tra bổ sung: truyền file nhị phân 256 KiB qua cầu TCP, TLS vẫn được xác minh ở client; kết quả đạt.
- Khởi động từ scripts/launch.py đã được kiểm tra thực tế: tự mở server cổng 5500 và giao diện; HELLO phản hồi đúng.
- Chưa đo tải lớn và chưa thử giữa hai máy vật lý. Không coi kết quả trên một máy là bằng chứng cho mọi cấu hình LAN.

## Các nhóm kiểm thử server

| STT | Kiểm tra | Kết quả | Thời gian (giây) |
| --- | --- | --- | --- |
| 1 | TLS handshake and protocol HELLO | PASS | 0.0 |
| 2 | Reject unauthenticated file operations | PASS | 0.0 |
| 3 | Registration recovers an empty uncommitted home | PASS | 0.0 |
| 4 | Register two independent users | PASS | 0.094 |
| 5 | Reject duplicate/invalid usernames and short passwords | PASS | 0.047 |
| 6 | Reject wrong password; close after five failed logins | PASS | 2.234 |
| 7 | Login and empty private directories | PASS | 0.0 |
| 8 | Nested folders, Unicode and JSON-safe filenames | PASS | 0.0 |
| 9 | Text upload/download with SHA-256 | PASS | 0.016 |
| 10 | Binary file crossing many frames | PASS | 0.734 |
| 11 | Zero-byte file transfer | PASS | 0.016 |
| 12 | Repeated directory listing retains all entries | PASS | 0.015 |
| 13 | No accidental overwrite; explicit overwrite works | PASS | 0.016 |
| 14 | Rename and move file/folder without overwriting | PASS | 0.016 |
| 15 | Only delete empty folders; file deletion works | PASS | 0.015 |
| 16 | Account isolation and traversal rejection | PASS | 0.0 |
| 17 | Symbolic-link escape blocked at every path component | PASS | 0.172 |
| 18 | Reject embedded NUL, malformed UTF-8 and backslashes | PASS | 0.0 |
| 19 | Fragmented and coalesced application frames | PASS | 2.11 |
| 20 | Oversized frame disconnects only that client | PASS | 2.046 |
| 21 | 100 MiB upload limit checked before allocation | PASS | 0.0 |
| 22 | Incorrect SHA-256 and short upload never committed | PASS | 0.016 |
| 23 | Interrupted upload cleanup and existing file preservation | PASS | 2.141 |
| 24 | Upload cancel cleans staging and retains session | PASS | 0.062 |
| 25 | Download cancel removes partial local file | PASS | 2.094 |
| 26 | Eight concurrent clients transfer distinct files | PASS | 2.141 |
| 27 | Concurrent non-overwrite commits produce one winner | PASS | 4.234 |
| 28 | Paused transfer does not block another session | PASS | 2.125 |
| 29 | Moved upload parent is revalidated before commit | PASS | 2.125 |
| 30 | A second server cannot reuse active storage | PASS | 0.094 |
| 31 | TLS rejects an untrusted server certificate | PASS | 2.078 |
| 32 | Logout removes access; another account has a clean session | PASS | 2.094 |
| 33 | SQLite stores salted password hashes, not passwords | PASS | 0.156 |
| 34 | Accounts and files persist after server restart | PASS | 0.0 |

## Kiểm tra giao diện

Kiểm tra mở cửa sổ Tkinter thật, gọi các thao tác GUI và truyền dữ liệu đến C server thật. Hộp thoại được cung cấp giá trị tự động để kiểm tra không cần nhập tay; không giả lập phản hồi server.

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

## Bằng chứng và chạy lại

- [Log kết quả server dạng JSON](ket_qua_server.json)
- [Log kết quả GUI dạng JSON](ket_qua_gui.json)
- [Ảnh đăng nhập thật](images/login.png)
- [Ảnh quản lý file thật](images/files.png)

Log chi tiết của lần kiểm thử server nằm trong test-results theo trường run của JSON. Các tài khoản alice_demo, bob_demo và gui_demo chỉ có trong dữ liệu kiểm thử riêng; không được tạo trong kho dữ liệu mặc định của người dùng.

```powershell
py tests/integration.py --wsl
py tests/gui_smoke.py --wsl
py tests/bridge_smoke.py --wsl
```

SHA-256 của bin/server đã kiểm tra:

`c284ff212c432609aa70bdf07eb2076ad3994cb2571b180562a80822c2771a05`

Kiểm tra chỉ sử dụng thư mục dữ liệu thử riêng, cổng tạm và dừng đúng tiến trình do kiểm tra tạo. Các upload dở dang, cạnh tranh đích ghi và lỗi kích thước/hash đều được kiểm tra qua giao thức thực.
