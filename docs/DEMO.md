# Hướng dẫn chạy và demo NetVault

## Demo nhanh trên máy hiện tại

1. Mở `BAT_DAU.cmd` tại gốc dự án. Cửa sổ server hiển thị `READY`; giữ cửa sổ đó mở.
2. Trên giao diện nhập `localhost`, cổng `5500`. Nhập tài khoản riêng, ví dụ `loi20235767`, mật khẩu tự chọn tối thiểu 8 byte; chọn **Tạo tài khoản mới** và xác nhận mật khẩu.
3. Tạo thư mục `BaoCao`; nhấp đúp để vào.
4. Chọn **Tải lên**, chọn `D:\Netdev\project\samples\note_demo.txt`. Có thể chọn thêm ảnh, PDF hoặc ZIP dưới 100 MiB.
5. Chọn file và bấm **Tải xuống**, chọn vị trí lưu khác. Dòng trạng thái xác nhận SHA-256 khớp.
6. Đổi tên file thành `Bao_cao_nhom.txt`. Có thể nhập `/Bao_cao_nhom.txt` để di chuyển về gốc tài khoản.
7. Xóa file, xóa thư mục sau khi đã làm rỗng. Nếu thử xóa thư mục chưa rỗng, server trả lỗi và giữ dữ liệu.
8. Mở thêm `CHAY_CLIENT.cmd`, tạo tài khoản khác. Tài khoản thứ hai có thư mục riêng, không thấy file của tài khoản thứ nhất.
9. Dừng server bằng Ctrl+C, chạy lại `CHAY_SERVER.cmd`, đăng nhập tài khoản cũ và xác nhận file chưa xóa vẫn còn.

Không cần mở hoặc chỉnh `account.txt`; tài khoản nằm trong SQLite do server quản lý.

## Ảnh/video nên ghi khi thuyết trình

- Cửa sổ server `READY` và giao diện đã đăng nhập bằng tên/MSSV thành viên.
- Thư mục có file vừa tải lên; file tải xuống mở đúng nội dung.
- Hai cửa sổ client của hai tài khoản, danh sách khác nhau.
- Lỗi trùng tên, lỗi xóa thư mục chưa rỗng hoặc đăng nhập sai.
- Terminal kết quả `CHAY_KIEM_THU.cmd` khi cần trình bày kiểm tra bảo vệ đường dẫn.

`docs/images/login.png` và `files.png` là ảnh giao diện thật từ kiểm thử tự động, dùng tài khoản thử `gui_demo`. Để có ảnh cá nhân của nhóm, chạy lại bằng tài khoản của mình và dùng Win+Shift+S hoặc quay video màn hình.

## Chạy hai máy qua LAN: server Linux

Giả sử IP LAN của máy server là **192.168.1.10**. Thay giá trị ví dụ này bằng IP thực tế của máy; hai máy cần liên lạc được với nhau.

Tại gốc dự án trên máy server Linux, tạo chứng chỉ riêng cho địa chỉ LAN:

```sh
./bin/server --init-cert --cert certs/lan.crt --key certs/lan.key \
  --san DNS:localhost,IP:127.0.0.1,IP:192.168.1.10
./bin/server --port 5500 --cert certs/lan.crt --key certs/lan.key
```

Server không ghi đè một cặp chứng chỉ đã có. Nếu IP thay đổi, dùng tên cặp file mới và truyền `--cert/--key` tương ứng.

Trên máy client Windows:

1. Cài Python 3.10+ có Tkinter, sao chép thư mục `client/` và file công khai `lan.crt` từ server. Không sao chép `lan.key` hoặc `data/`.
2. Chạy:

```powershell
py client/app.py --host 192.168.1.10 --port 5500 --cert lan.crt
```

Có thể mở giao diện bằng `CHAY_CLIENT.cmd`, điền IP/cổng và chọn chứng chỉ bằng nút **Chọn chứng chỉ server…**. Chứng chỉ phải chứa đúng IP kết nối, không dùng `localhost` trên máy thứ hai để trỏ đến server khác.

## Chạy hai máy khi server nằm trong WSL trên Windows

Máy hiện tại chạy được Windows client → localhost → WSL server. Kết nối từ máy khác vào cổng WSL còn phụ thuộc chế độ mạng WSL; dự án có cầu TCP Windows tùy chọn để demo mà không cần cấu hình portproxy.

Giả sử IP LAN của Windows là **192.168.1.10**:

1. Dừng server cũ. Tại PowerShell ở gốc dự án, tạo cặp chứng chỉ LAN mới:

```powershell
wsl -d docker-desktop --cd "D:\Netdev\project" --exec ./bin/server --init-cert --cert certs/lan.crt --key certs/lan.key --san "DNS:localhost,IP:127.0.0.1,IP:192.168.1.10"
```

2. Mở server C với chứng chỉ đó và giữ terminal mở:

```powershell
wsl -d docker-desktop --cd "D:\Netdev\project" --exec ./bin/server --port 5500 --cert certs/lan.crt --key certs/lan.key
```

3. Terminal Windows khác chạy cầu TCP:

```powershell
py scripts/lan_bridge.py --listen-port 5501 --target-port 5500
```

Nếu Windows hỏi quyền mạng cho Python, cho phép trên mạng riêng dùng để demo. Cầu chỉ chuyển tiếp byte TCP; đăng nhập, TLS, kiểm tra quyền và file vẫn do server C xử lý.

4. Máy client khác nhận `lan.crt`, chạy:

```powershell
py client/app.py --host 192.168.1.10 --port 5501 --cert lan.crt
```

Client kết nối cổng **5501** của Windows, cầu chuyển tới C server cổng **5500**. Ctrl+C dừng cầu. Việc demo trên hai máy vật lý chưa được thực hiện trong phiên triển khai này; đã kiểm tra TLS và truyền nhị phân xuyên qua cầu trên máy hiện tại bằng `tests/bridge_smoke.py`.

## Xử lý lỗi thường gặp

| Biểu hiện | Cách kiểm tra |
| --- | --- |
| Chưa có chứng chỉ | Chạy server trước; nếu ở máy khác, chọn `.crt` được server cung cấp |
| Chứng chỉ không khớp | Kiểm tra đúng `.crt` và IP/hostname nằm trong SAN; không tắt xác minh TLS |
| Connection refused | Server đã có `READY` chưa, IP/cổng có đúng không; máy khác không dùng localhost |
| Port 5500 bị chiếm | Giữ một server; nếu đổi cổng bằng `--port`, đổi cổng trên GUI tương ứng |
| Storage is already in use | Có server khác đang dùng cùng `data/`; dừng server cũ hoặc dùng `--data` thư mục khác |
| Phiên đóng sau khi để lâu | Server có timeout không hoạt động; đăng nhập lại |
| Tải lên bị từ chối | Kiểm tra file ≤100 MiB, thư mục đích tồn tại, tên đích có trùng không |
| Đăng nhập sai liên tiếp | Kiểm tra tên phân biệt hoa/thường; mỗi kết nối đóng sau 5 lần sai |
| GUI không mở | Chạy `py -m tkinter` để kiểm tra Python/Tkinter |
| Không chạy được binary | Cần Linux x86_64/WSL; chạy `chmod +x bin/server`, hoặc biên dịch bằng `make` |
