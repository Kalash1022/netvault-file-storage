# IT4062 – Bài tập tuần 5

**Lê Quang Lợi – MSSV 20235767**

## Nội dung

- `server.c`, `client.c`, `common.h`, `Makefile`: Bài 1 bắt buộc, ứng dụng đăng nhập/đăng xuất qua TCP.
- `account.txt`: dữ liệu mẫu, mỗi dòng `UserID Password Status` (`1` hoạt động, `0` đã khóa).
- `BAI2_GIAO_THUC_UDP.md`: bản thiết kế giao thức upload/download file UDP cho Bài 2 tùy chọn. Đây là tài liệu thiết kế, chưa có chương trình UDP.
- `KET_QUA_KIEM_THU.txt`: kết quả đã chạy với hai client TCP, trường hợp khóa tài khoản, TCP chia nhỏ/gộp lệnh và client tương tác.
- `anh_HW5_LeQuangLoi_20235767.png`: ảnh tổng hợp dựng từ log kiểm thử thực tế để xem nhanh kết quả.

## Chạy trên Windows

Giải nén toàn bộ ZIP vào một thư mục. Nhấp đúp `CHAY_THU.cmd`; file này mở server ở cổng `15505` rồi mở client. Nhấp đúp `MO_CLIENT_THU_HAI.cmd` nếu muốn mở client thứ hai. Hai cửa sổ client có thể đăng nhập cùng tài khoản:

```text
User ID: LeQuangLoi20235767
Password: Loi20235767
```

Để thử khóa sau **hơn 3 lần nhập sai**, dùng tài khoản `demo123`, nhập mật khẩu sai 4 lần. Ba lần đầu nhận `Wrong password (1/4)`, `(2/4)`, `(3/4)`; lần thứ tư nhận `Account is locked`. File `account.txt` sẽ đổi dòng đó thành `demo123 pass123 0`, vì trạng thái khóa phải được lưu lại. Muốn kiểm thử lại từ đầu, hãy đóng server và sửa trạng thái dòng đó về `1` bằng trình soạn thảo văn bản, rồi khởi động server lại.

Nếu chạy thủ công trong hai terminal PowerShell:

```powershell
cd "D:\Net dev\HW5"
.\server.exe 5500
```

Terminal còn lại:

```powershell
cd "D:\Net dev\HW5"
.\client.exe 127.0.0.1 5500
```

Số cổng phải giống nhau ở hai lệnh. Khi thử xong, chọn `3. Exit` ở client; đóng server bằng `Ctrl+C`. `account.txt` phải nằm trong **thư mục làm việc của server**. File `.cmd` đã tự chuyển đến đúng thư mục.

## Biên dịch trên Linux / môi trường GCC

Trong thư mục HW5:

```sh
make
./server 5500
```

Mở terminal khác ở cùng thư mục:

```sh
./client 127.0.0.1 5500
```

Trên Windows với bộ GCC/MinGW đầy đủ, dùng `mingw32-make`. Bản GCC cũ trên máy đã dùng tạo bài này có lỗi ở công cụ liên kết `collect2`, nên file `.exe` trong ZIP được biên dịch bằng GCC rồi liên kết trực tiếp bằng GNU ld; các file nguồn biên dịch với `-std=c99 -Wall -Wextra -pedantic -O2` không có cảnh báo. Nếu sửa mã nguồn, cần biên dịch lại trước khi chạy bản mới.

## Cách chương trình xử lý

Mỗi client giữ phiên đăng nhập riêng. Cùng một tài khoản có thể đăng nhập đồng thời trên nhiều client. Lần đăng nhập khác trong cùng client bị từ chối cho tới khi đăng xuất. Server giữ bộ đếm nhập sai theo tài khoản; đăng nhập đúng đặt lại bộ đếm. Lần sai thứ tư khóa tài khoản và ghi `Status=0` vào `account.txt`, nên khóa còn sau khi server chạy lại. Bộ đếm các lần sai *chưa đủ để khóa* chỉ nằm trong bộ nhớ, sẽ trở về 0 khi server khởi động lại; đề chỉ yêu cầu lưu trạng thái khóa.

Giao thức Bài 1 gửi mỗi lệnh/phản hồi trên một dòng kết thúc bằng `\n`. Server giữ bộ đệm riêng cho từng client và ghép các mảnh TCP cho tới dấu newline; cùng một lần `recv` có nhiều lệnh vẫn được xử lý riêng. Server dùng `select()` để phục vụ tối đa 32 client đồng thời trong một tiến trình.

## Ảnh kiểm thử để nộp

Nên chụp trực tiếp cửa sổ chương trình bằng **Win + Shift + S**:

1. Một client đăng nhập thành công bằng tài khoản có MSSV, sau đó thử đăng nhập tài khoản khác trong cùng client và đăng xuất.
2. Hai cửa sổ client cùng đăng nhập `LeQuangLoi20235767` để thấy cả hai đều thành công.
3. Bốn lần sai mật khẩu của `demo123`, sau đó mở `account.txt` để thấy `Status=0`.

`KET_QUA_KIEM_THU.txt` là log kiểm thử tự động, không phải ảnh chụp màn hình. ZIP chưa chứa ảnh chụp cửa sổ chương trình thực; bạn cần chụp trong phiên chạy của mình nếu nơi nộp yêu cầu ảnh.

File nộp: `LeQuangLoi_20235767_HW5.zip`.
