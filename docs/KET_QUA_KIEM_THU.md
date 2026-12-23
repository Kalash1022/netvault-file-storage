# Kiểm thử NetVault Simple — 23/12/2026

Kiểm thử trên Windows 11 với server C x86-64 biên dịch bằng GCC 15.2.0/musl, chạy trong WSL `docker-desktop`; client Python 3.11/Tkinter trên Windows. Các bài test dùng thư mục dữ liệu và cổng riêng.

| Phạm vi | Kết quả |
| --- | --- |
| Kiểm thử tích hợp client/server | 32/32 nhóm PASS |
| Thao tác giao diện Tkinter | 10/10 PASS |
| Kiểm thử đồng thời | 24 client, mỗi client 5 vòng; 120 upload + 120 download, so sánh byte, PASS |
| Số luồng server tại điểm chờ đồng thời | 26 (24 client thử tải, 1 kết nối quản lý thử nghiệm và 1 luồng chính) |
| Thời gian bài thử đồng thời | 8,64 giây cho lần chạy đã ghi nhận; không phải benchmark hiệu năng |
| Tên thành phần đường dẫn | 255 byte được chấp nhận; 256 byte bị từ chối, PASS |

32 nhóm bao gồm đăng ký/đăng nhập/đăng xuất; cô lập tài khoản; thư mục lồng nhau; các file rỗng, văn bản và nhị phân; đổi tên/xóa; xử lý đường dẫn sai và symlink; khung TCP chia/gộp; ngắt truyền và không ghi đè dữ liệu cũ; nhiều client và tranh chấp ghi; dừng/khởi động lại và tính bền vững dữ liệu.

Giao diện được điều khiển tự động bằng callback, dùng server C và kết nối TCP thật. Ảnh `images/login.png`, `images/files.png` là ảnh chụp cửa sổ thật từ lần kiểm thử, với tài khoản thử `gui_demo`.

Chạy lại trên máy này, sau khi đã có `bin/server-simple`:

```powershell
py tests/integration.py --wsl
py tests/gui_smoke.py --wsl
py tests/stress.py --wsl
```

JSON của lần chạy: `bao-cao/latest.json`, `bao-cao/gui.json`, `bao-cao/stress.json`. `tests/stress.py` lấy số luồng tại thời điểm các client đã đăng nhập, không phải giám sát liên tục sau kiểm thử.

Chưa kiểm tra trên hai máy vật lý, mạng Internet thực tế, tải kéo dài hay toàn bộ 64 kết nối. TCP không mã hóa; chỉ dùng tài khoản thử và mạng tin cậy. Giới hạn thử nghiệm không chứng minh hệ thống ổn định trong mọi điều kiện.
