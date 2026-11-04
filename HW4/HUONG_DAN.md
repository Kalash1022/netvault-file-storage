# IT4062 – Bài tập tuần 4

Sinh viên: **Lê Quang Lợi**, MSSV **20235767**.

## Nội dung

- `Bai1`: TCP server/client tách số và chữ; ký tự khác chữ-số trả `Error`.
- `Bai2`: TCP server/client truyền file nhị phân tới 100 MB vào thư mục `Bai2/uploads`; từ chối tên trùng và thông báo khi truyền bị ngắt.
- Mỗi bài có Makefile tạo đúng tên chương trình `server` và `client` trên Linux, `server.exe` và `client.exe` trên Windows.

TCP là dòng byte, nên bài 1 gửi độ dài 4 byte trước yêu cầu và phản hồi. Bài 2 gửi độ dài tên file, tên file, kích thước 8 byte rồi dữ liệu file theo từng khối 16 KB. `send_all` và `recv_all` lặp đến khi đủ số byte; server chỉ báo thành công sau khi ghi đủ file.

## Chạy trên Windows

Trong thư mục `HW4`, nhấp đúp `CHAY_THU_BAI1.cmd`, nhập lần lượt:

```text
1a2b3cd
LeQuangLoi20235767
123
abcd
Ab15CD$
```

Nhấn Enter ở dòng rỗng để thoát client. Chụp hai cửa sổ client/server, rồi đóng cửa sổ server.

Tiếp theo nhấp đúp `CHAY_THU_BAI2.cmd`. Nhập đường dẫn file mẫu hiện trên màn hình (có thể copy):

```text
D:\Net dev\HW4\mau_LeQuangLoi_20235767.txt
```

Nhập lại cùng đường dẫn để kiểm tra tên trùng. Nhập một đường dẫn không tồn tại để kiểm tra lỗi không tìm thấy file. File nhận được nằm trong `Bai2/uploads`. Nếu file mẫu đã có ở đó từ lần chạy trước, chương trình báo trùng ngay lần đầu; hãy đổi tên bản file nguồn trước khi thử lại.

Với PowerShell, có thể chạy thủ công bằng hai terminal. Terminal server:

```powershell
cd "D:\Net dev\HW4\Bai1"
.\server.exe 15651
```

Terminal client:

```powershell
cd "D:\Net dev\HW4\Bai1"
.\client.exe 127.0.0.1 15651
```

Thay `Bai1` bằng `Bai2` và dùng cổng `15652` cho bài 2.

## Biên dịch trên Linux hoặc OnlineGDB

Trong thư mục `HW4`:

```sh
make
```

Sau đó mở hai terminal cho từng bài:

```sh
cd Bai1
./server 15651
```

Terminal thứ hai ở cùng thư mục:

```sh
./client 127.0.0.1 15651
```

Làm tương tự cho `Bai2` với cổng `15652`. Với bài 2, server cần quyền tạo thư mục `uploads` trong thư mục chạy.

## Kết quả kiểm thử và ảnh

`KET_QUA_BAI1.txt` và `KET_QUA_BAI2.txt` là đầu ra thực tế của lần chạy kiểm thử. Bài 1 đạt các ca chữ-số, chỉ chữ, chỉ số, ký tự `$` và yêu cầu TCP gửi thành từng byte. Bài 2 đã kiểm tra file 256 KB bằng SHA-256, file rỗng, file 100 MB, không có file, trùng tên và ngắt kết nối giữa chừng.

Các ảnh PNG đi kèm là **ảnh trình bày từ log kiểm thử**, giúp xem nhanh Input/Output. Để nộp đúng yêu cầu ảnh chụp màn hình, bạn nên tự chạy hai file `.cmd` rồi chụp cửa sổ chương trình thực bằng **Win + Shift + S**; để thấy cả hai phía hãy đặt cửa sổ client/server cạnh nhau.

Tên file nộp đã chuẩn bị: `LeQuangLoi_20235767_HW4.zip`.
