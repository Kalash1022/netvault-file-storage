# Bài tập tuần 3 – IT4062

Sinh viên: **Lê Quang Lợi**  
MSSV: **20235767**

## Cấu trúc bài

- `Bai1`: UDP client/server tách chuỗi chữ số và chuỗi chữ cái.
- `Bai2`: UDP client/server phân giải tên miền hoặc IPv4.
- Mỗi thư mục có `server.c`, `client.c`, `common.h` và `Makefile`; file thực thi được tạo đúng tên `server` và `client` trên Linux.
- Makefile ngoài cùng gọi Makefile của cả hai bài.

Mỗi yêu cầu và toàn bộ phản hồi tương ứng được gửi trong một UDP datagram. Bài 1 đặt hai chuỗi trong cùng phản hồi, phân cách bằng newline, để UDP không thể làm đảo thứ tự hai kết quả. Client có thời gian chờ 5 giây để không treo vô hạn nếu server chưa chạy.

## Chạy nhanh trên Windows

Nhấp đúp lần lượt:

1. `CHAY_THU_BAI1.cmd`
2. `CHAY_THU_BAI2.cmd`

Mỗi file mở server trong một cửa sổ riêng rồi chạy client. Nhập từng dữ liệu gợi ý; nhập một dòng rỗng để thoát client. Sau khi chụp màn hình, đóng cửa sổ server bằng nút X hoặc `Ctrl+C`.

### Chạy thủ công bài 1

Mở terminal thứ nhất:

```powershell
cd "D:\Net dev\HW3\Bai1"
.\server.exe 15501
```

Mở terminal thứ hai:

```powershell
cd "D:\Net dev\HW3\Bai1"
.\client.exe 127.0.0.1 15501
```

### Chạy thủ công bài 2

Terminal thứ nhất:

```powershell
cd "D:\Net dev\HW3\Bai2"
.\server.exe 15502
```

Terminal thứ hai:

```powershell
cd "D:\Net dev\HW3\Bai2"
.\client.exe 127.0.0.1 15502
```

## Chạy trên Linux hoặc OnlineGDB

Trong thư mục `HW3`, biên dịch cả hai bài:

```sh
make
```

Chạy kiểm thử tự động:

```sh
sh CHAY_THU_BAI1.sh
sh CHAY_THU_BAI2.sh
```

Hoặc mở hai terminal và chạy `./server 15501` trước, sau đó chạy `./client 127.0.0.1 15501` trong thư mục `Bai1`. Với `Bai2`, dùng cổng `15502`.

## Ca kiểm thử cá nhân hóa

### Bài 1

| Input | Output |
|---|---|
| `1a2b3cd` | `123`, sau đó `abcd` |
| `LeQuangLoi20235767` | `20235767`, sau đó `LeQuangLoi` |
| `123` | `123` |
| `abcd` | `abcd` |
| `Ab15CD$` | `Error` |

### Bài 2

| Input | Output |
|---|---|
| `dns.google` | `Official IP` và có thể có `Alias IP` |
| `8.8.8.8` | `Official name: dns.google` |
| `lequangloi-20235767.invalid` | `Not found information` |
| `259.12.34.12` | `IP Address is invalid` |
| `1.2.3` | `IP Address is invalid` |

DNS thay đổi theo thời điểm và mạng sử dụng nên thứ tự `8.8.8.8` và `8.8.4.4` có thể đổi. Đây không phải lỗi chương trình.

## Kết quả và file nộp

`KET_QUA_BAI1.txt` và `KET_QUA_BAI2.txt` là bản ghi chạy client/server thật. Hai ảnh PNG kèm theo trình bày các kết quả với tên và MSSV cá nhân hóa. Có thể nộp ảnh này, nhưng nên tự mở các file `.cmd` và chụp thêm hai cửa sổ client/server để thể hiện phiên chạy trên máy của bạn.

File nộp cuối cùng: `LeQuangLoi_20235767_HW3.zip`.
