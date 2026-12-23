# NetVault Simple — Lưu trữ file qua mạng

Bản gọn của dự án: **server C + giao diện Python/Tkinter**, dùng socket TCP trực tiếp. Không cần chứng chỉ, không có cầu LAN và không có nút hủy truyền.

## Chạy trên máy hiện tại

1. Mở **BAT_DAU.cmd** trong thư mục dự án.
2. Giữ địa chỉ **localhost**, cổng **5550**.
3. Nhập tên và mật khẩu, bấm **Tạo tài khoản**; nhập lại mật khẩu để xác nhận.
4. Sau khi đăng nhập, dùng các nút Tải lên, Tải xuống, Tạo thư mục, Đổi tên / Di chuyển và Xóa.

Có thể mở riêng **CHAY_SERVER.cmd** và **CHAY_CLIENT.cmd**. Mở thêm CHAY_CLIENT.cmd để thử nhiều tài khoản.

Bản này dùng TCP thuần, dữ liệu trên đường truyền không được mã hóa. Dùng tài khoản thử khi demo trong mạng tin cậy.

## Những chức năng giữ lại

- Đăng ký, đăng nhập, đăng xuất.
- Mỗi tài khoản có thư mục riêng; server chặn truy cập vượt ra ngoài.
- Truyền file văn bản, ảnh, PDF, ZIP và file nhị phân.
- Tạo và mở thư mục con; đổi tên, di chuyển, xóa file và xóa thư mục rỗng.
- Lưu tài khoản và file sau khi khởi động lại.
- Nhiều client cùng kết nối; thanh tiến độ khi truyền file.

Tài khoản được lưu trong SQLite, mật khẩu được băm với salt. Giữ cách lưu này để không phải quản lý file tài khoản thủ công.

## Các phiên bản

Nhánh `main` chứa bản đơn giản TCP, dùng cổng 5550 và dữ liệu mặc định `data/simple/`. Phiên bản TLS trước đây nằm tại commit `c429a5c` trong lịch sử Git. Binary và dữ liệu không được đưa lên Git, cần biên dịch sau khi clone.

## Mã nguồn cần đọc

- **src/server.c**: mở socket, tạo luồng cho client, xử lý các lệnh và truyền file.
- **src/storage.c**: tài khoản SQLite và thư mục riêng.
- **src/protocol.c**: đọc/ghi đủ một thông điệp TCP.
- **client/protocol.py**: gửi lệnh từ Python đến server.
- **client/app.py**: giao diện đăng nhập và quản lý file.

GUI chạy mạng trong một worker thread nên vẫn phản hồi khi truyền file.

## Biên dịch trên Ubuntu/Linux

Cài công cụ nếu chưa có:

~~~sh
sudo apt install build-essential libssl-dev libsqlite3-dev python3-tk
make
./bin/server-simple --port 5550
~~~

Gói libssl-dev chỉ cung cấp libcrypto để băm mật khẩu; server không dùng TLS. File Makefile liên kết libcrypto và SQLite, không liên kết libssl.

Terminal khác:

~~~sh
python3 client/app.py --host localhost --port 5550
~~~

Sau khi clone mã nguồn từ Git, chạy `make` trong Linux/WSL có GCC và thư viện cần thiết để tạo binary. Binary, dữ liệu người dùng và công cụ tạm không được đưa vào Git. Trên máy hiện tại, binary đã được biên dịch bằng GCC/musl để chạy thử.

## Kiểm tra và đọc thêm

Windows hiện tại:

~~~powershell
py tests/integration.py --wsl
py tests/gui_smoke.py --wsl
py tests/stress.py --wsl
~~~

Hoặc mở CHAY_KIEM_THU.cmd để chạy kiểm thử tích hợp. Các bộ kiểm tra tự tạo server, cổng và dữ liệu thử riêng. Bài thử stress ghi nhận 24 client và 120 lượt tải lên/tải xuống trong lần chạy ngày 23/12/2026; xem `docs/KET_QUA_KIEM_THU.md`.

- [Demo và xử lý lỗi](docs/DEMO.md)
- [Giải thích thiết kế](docs/THIET_KE.md)
- [Giao thức TCP](docs/GIAO_THUC.md)
- [Kết quả kiểm thử](docs/KET_QUA_KIEM_THU.md)

Giới hạn: 100 MiB/file, 2000 mục/thư mục, đường dẫn dưới 1024 byte, tối đa 64 kết nối. Server chỉ xóa thư mục rỗng. Một phiên không hoạt động có thể bị đóng sau 2 phút.

File tải lên được ghi tạm, chỉ công bố khi nhận đủ số byte; mất kết nối không làm thay thế file đích cũ. Bản gọn không tính SHA-256 riêng cho file và không hỗ trợ tiếp tục/hủy truyền.
