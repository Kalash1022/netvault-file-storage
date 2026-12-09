# Thiết kế bản NetVault Simple

## Luồng hoạt động

~~~mermaid
flowchart LR
    GUI[GUI Python/Tkinter] <-->|TCP / NVP2| C[Server C]
    C --> DB[(SQLite: tài khoản)]
    C --> FS[Thư mục riêng theo ID]
~~~

Server nhận kết nối và tạo một pthread cho mỗi client. Sau LOGIN thành công, phiên giữ ID tài khoản và descriptor thư mục gốc. Mọi thao tác file dùng gốc này; client không được tự chọn ID tài khoản khác.

GUI chỉ hiển thị và gửi lệnh, còn quyền truy cập do server kiểm tra.

## Các phần chính

| File | Nhiệm vụ |
| --- | --- |
| server.c | Socket, phiên đăng nhập, xử lý lệnh và truyền file |
| storage.c | SQLite, băm mật khẩu, kiểm tra đường dẫn |
| protocol.c | Header, frame TCP và JSON phản hồi |
| protocol.py | API client: login, list, upload, download |
| app.py | Biểu mẫu đăng nhập và bảng file |

## Lưu tài khoản và file

SQLite giữ username duy nhất, salt 16 byte và hash PBKDF2-HMAC-SHA256 32 byte, 200000 vòng. Không lưu mật khẩu rõ trong cơ sở dữ liệu.

~~~text
data/simple/
  accounts.sqlite3
  server.lock
  users/
    1/
    2/
  transfers/
~~~

Đăng ký tạo tài khoản và thư mục theo ID trong một transaction. Khóa storage ngăn hai server dùng cùng một kho dữ liệu.

## Đường dẫn và truyền file

Server chuẩn hóa đường dẫn, từ chối đi vượt gốc; mở từng thành phần bằng openat/O_NOFOLLOW để không đi theo symlink ra ngoài. Mutex bảo vệ các thao tác đổi tên và công bố file.

Upload gửi đường dẫn và kích thước, sau đó các khối 64 KiB. Server ghi vùng tạm; COMMIT chỉ thành công khi nhận đủ số byte. Download gửi kích thước, dữ liệu rồi END. Client cũng ghi tạm và chỉ công bố khi nhận đủ.

Không giữ mutex filesystem trong suốt lượt truyền mạng, nên client chậm không khóa tất cả client khác.

## Phần đã bỏ để dễ học

TLS/chứng chỉ, sinh khóa, chọn chứng chỉ trên GUI, cầu TCP cho LAN, hủy truyền và SHA-256 riêng cho file. Socket giờ dùng trực tiếp recv/send. OpenSSL chỉ còn được dùng để băm mật khẩu và sinh tên file tạm ngẫu nhiên.

Bản này dùng TCP thuần cho demo mạng tin cậy. Chưa có quota tổng theo tài khoản, khôi phục mật khẩu, tiếp tục truyền hoặc quản trị người dùng.

## Giao diện thật

![Đăng nhập](images/login.png)

![Danh sách file](images/files.png)

Xem [giao thức](GIAO_THUC.md) và [kết quả kiểm thử](KET_QUA_KIEM_THU.md).
