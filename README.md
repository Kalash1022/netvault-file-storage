# NetVault — Ứng dụng lưu trữ file qua mạng

Server **C trên Linux/WSL**, client **Python/Tkinter có giao diện đồ họa**, kết nối TCP qua TLS. Dự án thực hiện các chức năng trong đề tài nhóm: đăng ký, đăng nhập, cấp thư mục riêng, tải file lên/xuống và quản lý file/thư mục con.

## Lấy mã nguồn từ GitHub

```sh
git clone https://github.com/Kalash1022/netvault-file-storage.git
cd netvault-file-storage
```

Repo riêng tư cần tài khoản được cấp quyền. Bản clone chứa mã nguồn và tài liệu; không chứa binary `bin/server`, tài khoản, file người dùng hoặc khóa TLS. Trên máy mới, biên dịch server theo phần Linux/Ubuntu bên dưới trước khi chạy. Server sẽ tự tạo chứng chỉ và kho dữ liệu khi khởi động; client ở máy khác cần nhận file `.crt` công khai từ server.

## Chạy ngay trên máy Windows hiện tại

1. Mở **`D:\Netdev\project\BAT_DAU.cmd`**. Chương trình mở server C trong WSL `docker-desktop`, sau đó mở giao diện.
2. Giữ địa chỉ **localhost**, cổng **5500**.
3. Nhập tên đăng nhập và mật khẩu, chọn **Tạo tài khoản mới**, xác nhận mật khẩu. Tài khoản mới được đăng nhập ngay.
4. Dùng **+ Thư mục**, **↑ Tải lên**, **↓ Tải xuống**, **Đổi tên / Di chuyển**, **Xóa**. Nhấp đúp để vào thư mục; nút ↑ cạnh đường dẫn để lên thư mục cha.

Không cần cài thư viện Python bên ngoài. Máy hiện có Python 3.11/Tkinter và WSL; đã có `bin/server` Linux x86_64 chạy sẵn. Server tự tạo cặp chứng chỉ tại `certs/` nếu cả hai file chưa tồn tại.

Nếu muốn mở riêng từng thành phần:

| File | Công dụng |
| --- | --- |
| `CHAY_SERVER.cmd` | Mở server C, cổng 5500; Ctrl+C để dừng |
| `CHAY_CLIENT.cmd` | Mở thêm một cửa sổ client; có thể mở nhiều lần |
| `BAT_DAU.cmd` | Khởi động server nếu cần, rồi mở client |
| `CHAY_KIEM_THU.cmd` | Kiểm thử tích hợp bằng server thật và kết nối TLS thật |

Tên đăng nhập phân biệt hoa/thường, dài 3–32 ký tự `A-Z a-z 0-9 _ -`; mật khẩu 8–128 byte UTF-8. Không có tài khoản mặc định hoặc mật khẩu quản trị được cài sẵn.

## Chức năng đã có

| Yêu cầu | Thực hiện |
| --- | --- |
| Đăng ký tài khoản | SQLite, kiểm tra trùng tên; mật khẩu lưu bằng PBKDF2-HMAC-SHA256 + salt ngẫu nhiên |
| Đăng nhập/đăng xuất | Phiên gắn với kết nối TLS; đăng xuất xóa trạng thái phiên |
| Cấp thư mục riêng | Server tạo `data/users/<id>/` khi đăng ký |
| Chỉ truy cập thư mục được cấp | Chuẩn hóa đường dẫn và mở từng thành phần bằng `openat`/`O_NOFOLLOW`; chặn vượt gốc và symlink |
| Tải lên/tải xuống | Truyền nhị phân theo khối; có tiến độ, hủy và kiểm tra SHA-256 |
| Thư mục con | Tạo, xem danh sách, vào/ra thư mục |
| Thao tác file/thư mục | Đổi tên/di chuyển trong tài khoản, xóa file, xóa thư mục rỗng |
| Nhiều người dùng | Một pthread cho mỗi kết nối, tối đa 64 client |
| Lưu dữ liệu | Tài khoản và file giữ lại sau khi server khởi động lại |

Giới hạn hiện tại: 100 MiB/file, 2000 mục trong một danh sách thư mục, đường dẫn dưới 1024 byte. Upload chưa hoàn tất không thay thế file đích. Ghi đè phải được người dùng xác nhận. Hủy download đóng phiên để không giữ các frame chưa đọc; đăng nhập lại để tiếp tục.

## Cấu trúc dự án

```text
project/
  src/server.c           TCP/TLS, pthread, phiên đăng nhập, truyền file
  src/storage.c          SQLite, mật khẩu, thư mục riêng, kiểm tra đường dẫn
  src/protocol.c         Đọc/ghi frame, mã hóa JSON phản hồi
  client/app.py          Giao diện Tkinter tiếng Việt
  client/protocol.py     Kết nối TLS và API client
  scripts/launch.py      Khởi động thuận tiện trên máy Windows hiện tại
  scripts/lan_bridge.py  Cầu TCP tùy chọn cho WSL khi demo qua LAN
  tests/                Kiểm thử server, GUI và cầu LAN
  samples/              File mẫu để tải lên
  docs/                 Thiết kế, giao thức, kịch bản demo, kết quả và ảnh thật
  bin/server            File thực thi Linux x86_64 chạy sẵn
  certs/                Chứng chỉ công khai và khóa riêng do server tạo
  data/                 Dữ liệu thật được tạo khi chạy; không đưa vào Git
```

## Biên dịch trên Linux/Ubuntu

```sh
sudo apt update
sudo apt install build-essential libssl-dev libsqlite3-dev python3-tk
make
./bin/server --port 5500
```

Terminal khác, tại gốc dự án:

```sh
python3 client/app.py --host localhost --port 5500
```

Makefile dùng GCC C11, pthread, OpenSSL và SQLite. File Linux chạy sẵn trên máy hiện tại được biên dịch tĩnh bằng **TCC 0.9.28rc + musl, OpenSSL 3.5.10 và SQLite 3.53.4**, đã chạy kiểm thử trong WSL. Không khẳng định đã chạy GCC trên máy này. Nếu mất quyền thực thi khi sao chép: `chmod +x bin/server`.

Các gói dựng bản chạy sẵn chỉ được đặt trong môi trường tạm rồi dọn; không cài vào distro Docker Desktop. Để làm việc C thường xuyên, nhóm nên dùng Ubuntu/WSL Ubuntu có GCC/Make như các lệnh trên. Có thể đổi tên distro trong các `.cmd` nếu chuyển môi trường.

## Kiểm thử và demo

Windows hiện tại:

```powershell
py tests/integration.py --wsl
py tests/gui_smoke.py --wsl
py tests/bridge_smoke.py --wsl
```

Linux có desktop:

```sh
make test
python3 tests/gui_smoke.py
python3 tests/bridge_smoke.py
```

`integration.py` tự mở server trên cổng tạm, dùng dữ liệu thử riêng và dừng server sau kiểm tra. `gui_smoke.py` cần desktop hiển thị; thao tác giao diện thật với server thật, tự cung cấp giá trị cho hộp thoại. Hai ảnh `docs/images/` là ảnh chụp cửa sổ thật từ lần kiểm tra GUI. Chưa kiểm thử trên hai máy vật lý khác nhau; cầu TCP đã được kiểm tra trên máy hiện tại.

- [Kịch bản demo và chạy trên hai máy](docs/DEMO.md)
- [Thiết kế và giải thích để trình bày](docs/THIET_KE.md)
- [Đặc tả giao thức](docs/GIAO_THUC.md)
- [Kết quả kiểm thử](docs/KET_QUA_KIEM_THU.md)

## Lưu ý vận hành

Server cần quyền ghi vào `data/`; chỉ một server được mở cùng một thư mục dữ liệu. Khi khởi động, server dọn các upload tạm còn sót. Dừng server trước khi sao lưu toàn bộ `data/`; không sửa SQLite bằng công cụ Windows trong khi server Linux đang dùng nó.

Chỉ chia sẻ `certs/server.crt` với máy client. Giữ `server.key` và `data/` trên máy server; `.gitignore` đã loại chúng cùng dữ liệu kiểm thử khỏi Git. Client kiểm tra đúng chứng chỉ và đúng hostname/IP, không tắt xác minh TLS.

Đây là phiên bản đồ án: chưa có khôi phục mật khẩu, quota tổng cho từng tài khoản, quản trị người dùng hoặc giới hạn thử mật khẩu theo IP. Phiên không hoạt động có thể hết hạn sau 5 phút; mỗi kết nối đóng sau 5 lần đăng nhập sai. Các giới hạn này được ghi rõ để nhóm trình bày đúng phạm vi thực hiện.
