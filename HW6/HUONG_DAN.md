# IT4062 – Bài tập tuần 6

**Lê Quang Lợi – 20235767**

HW6 có hai bài. `Bai1` là TCP server đa luồng mã hóa/giải mã file Caesar. `Bai2` là TCP server đăng nhập/đăng xuất dùng `fork()` trên Linux. Mỗi bài có `server.c`, `client.c`, `Makefile` riêng vì tên chương trình theo đề đều là `server` và `client`.

## Bài 1: Caesar qua TCP, server đa luồng

Trên Windows, mở `Bai1/CHAY_THU.cmd`. File này mở server ở cổng 15761 và client. Ở client:

1. Chọn `1. Encrypt file`.
2. Nhập khóa `3`.
3. Nhập đường dẫn `D:\Net dev\HW6\Bai1\mau_LeQuangLoi_20235767.txt`.
4. Client in `Successful encryption` và đường dẫn file kết quả trong `Bai1/output`.
5. Chọn `2. Decrypt file`, khóa `3`, rồi nhập đường dẫn file `.enc` vừa in trên màn hình.
6. Mở file `.dec` để xác nhận nội dung giống file gốc. Chọn `3` để thoát, đóng server bằng `Ctrl+C`.

Để chụp màn hình, đặt cửa sổ server và client cạnh nhau. Chụp kết quả mã hóa, giải mã và đường dẫn file `.enc/.dec`; có thể mở file kết quả trong VS Code để thấy nội dung `Le Quang Loi 20235767`.

Trên Linux, trong `Bai1`, chạy `make`, rồi ở terminal 1 `./server 15761`, terminal 2 `./client 127.0.0.1 15761`. Hoặc chạy `sh CHAY_LINUX.sh` để script mở server tạm và cho nhập lệnh client.

### Giao thức Bài 1

Mỗi thông điệp có 3 byte header: `Opcode` 1 byte, `Length` 2 byte theo thứ tự byte mạng, sau đó đúng `Length` byte payload. `Opcode=0/1` gửi khóa Caesar dưới dạng chữ số ASCII 0–25; `Opcode=2` gửi khối file; `Opcode=2, Length=0` báo hết file; `Opcode=3, Length=0` báo lỗi. TCP là dòng byte nên các hàm gửi/nhận lặp cho tới khi đủ số byte, kể cả khi một header bị chia thành nhiều lần nhận. Server tạo một luồng riêng cho mỗi kết nối, lưu file nhận vào `server_files`, tạo file kết quả rồi gửi trả; cả hai file tạm đều bị xóa sau phiên.

Caesar chỉ dịch chữ cái Latin `A-Z`, `a-z`; chữ số, dấu câu và byte nhị phân khác được giữ nguyên. Ví dụ `Hello Zebra 20235767` với khóa 3 thành `Khoor Cheud 20235767`.

## Bài 2: đăng nhập TCP bằng `fork()`

`Bai2/server.c` là bản POSIX/Linux **thực sự gọi `fork()` sau mỗi `accept()`**. Tiến trình cha tiếp tục nhận kết nối; mỗi tiến trình con xử lý một client. Các tiến trình con khóa file `auth.lock` bằng `fcntl()` trước khi đọc/cập nhật `account.txt` và `attempts.txt`, nên các lần sai từ các client khác nhau được cộng đúng vào cùng tài khoản. Lần nhập sai thứ tư khóa tài khoản; trạng thái `0` và số lần sai còn sau khi server khởi động lại.

Trên Linux, trong `Bai2`:

```sh
make
./server 15762
```

Terminal thứ hai:

```sh
./client 127.0.0.1 15762
```

Mở terminal thứ ba với cùng lệnh client để thử hai cửa sổ đăng nhập cùng `LeQuangLoi20235767` / `Loi20235767`. Có thể dùng `sh CHAY_LINUX.sh` nếu muốn chạy server và client trong một terminal. Để chụp kết quả `fork()` thật, chụp hai client cùng server trên Linux.

### Chạy thử Bài 2 trên máy Windows này

Windows không có `fork()`. File `Bai2/server.exe` đi kèm được biên dịch từ `server_windows_demo.c` và dùng `select()` để mô phỏng **hành vi đăng nhập**, không chứng minh kỹ thuật `fork()`. Nhấp đúp `Bai2/CHAY_THU_WINDOWS.cmd`, rồi `Bai2/MO_CLIENT_THU_HAI.cmd` để thử hai client. Bản Linux `server.c` và file thực thi Linux `server` trong ZIP mới là bài dùng `fork()`.

Tài khoản mẫu trong `Bai2/account.txt`:

```text
LeQuangLoi20235767 Loi20235767 1
demo123 pass123 1
locked_demo locked123 0
```

Muốn thử khóa, nhập mật khẩu sai của `demo123` bốn lần. Sau đó `account.txt` sẽ thành `demo123 pass123 0`. Muốn thử lại, đóng server, sửa trạng thái về `1` và xóa `attempts.txt` nếu đang thử bản Linux, rồi khởi động server lại.

## Kiểm thử đã thực hiện

- Bài 1: mã hóa/giải mã file văn bản, file nhị phân 204.800 byte, file rỗng, 8 client đồng thời, header TCP gửi từng byte và xóa file tạm sau phiên.
- Bài 2 Linux `fork()` thật: hai client đồng thời, 4 mật khẩu sai gửi từ 4 tiến trình con, khóa toàn cục bằng `fcntl`, giữ trạng thái sau khi khởi động lại.
- Bài 2 demo Windows: kiểm tra giao diện client và các kết quả đăng nhập, đăng xuất, khóa tài khoản.

Các file `KET_QUA_BAI1.txt`, `KET_QUA_BAI2_LINUX.txt`, `KET_QUA_BAI2_WINDOWS.txt` lưu log chạy thật. Ảnh PNG nếu có trong ZIP là ảnh trình bày từ log, không phải ảnh chụp cửa sổ terminal. Bạn nên tự chụp bằng **Win + Shift + S** khi chạy các file `.cmd`; với Bài 2 cần chạy trên Linux để thể hiện `fork()` thật.

File nộp: `LeQuangLoi_20235767_HW6.zip`.
