# Demo bản gọn

## Trên một máy

1. Mở BAT_DAU.cmd. Server C cổng 5550 và giao diện được mở.
2. Tạo tài khoản, ví dụ loi20235767, với mật khẩu thử từ 8 byte trở lên.
3. Tạo thư mục BaoCao và nhấp đúp để vào.
4. Tải lên samples/note_demo.txt hoặc file PDF/ảnh dưới 100 MiB.
5. Chọn file, tải xuống một vị trí khác và mở kiểm tra nội dung.
6. Đổi tên file hoặc nhập đường dẫn đích để di chuyển trong tài khoản.
7. Xóa file rồi xóa thư mục rỗng.
8. Mở thêm CHAY_CLIENT.cmd, tạo tài khoản khác và xác nhận danh sách riêng.
9. Dừng server bằng Ctrl+C, chạy lại và đăng nhập tài khoản cũ.

Đây là TCP thuần để demo; không dùng mật khẩu thật. Không cần mở hay thay đổi server.key/server.crt.

## Hai máy

Nếu server chạy trên Linux, ví dụ IP 192.168.1.10:

~~~sh
./bin/server-simple --port 5550
~~~

Trên máy client có Python/Tkinter:

~~~powershell
py client/app.py --host 192.168.1.10 --port 5550
~~~

Thay IP ví dụ bằng IP thực tế. Khi dùng server trong WSL trên Windows, việc máy khác truy cập cổng WSL phụ thuộc cấu hình mạng/forward cổng; bản này không kèm cầu LAN. Demo hai máy vật lý chưa được kiểm tra trong phiên triển khai.

## Lỗi thường gặp

| Lỗi | Xử lý |
| --- | --- |
| Không kết nối được | Kiểm tra server READY, IP và cổng 5550 |
| Nhầm bản cũ | Bản gọn dùng bin/server-simple, NVP2 và cổng 5550 |
| Chưa có binary | Chạy make trên Linux/Ubuntu |
| Storage is already in use | Dừng server khác đang dùng cùng kho dữ liệu |
| Trùng tên | Chọn tên khác hoặc xác nhận ghi đè khi tải lên |
| Thư mục chưa rỗng | Xóa các mục bên trong trước |
| Phiên bị đóng sau khi để lâu | Đăng nhập lại |

Tên tài khoản phân biệt hoa/thường, 3–32 ký tự A-Z, a-z, 0-9, _ hoặc -. Mật khẩu 8–128 byte UTF-8.
