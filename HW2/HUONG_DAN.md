# Bài tập tuần 2 – IT4062

Sinh viên: **Lê Quang Lợi**  
MSSV: **20235767**

## Chức năng

Chương trình nhận đúng một tham số dòng lệnh:

```text
./resolver parameter
```

- Nếu tham số là IPv4 hợp lệ, chương trình tra cứu ngược và in tên miền chính cùng các tên phụ.
- Nếu tham số không phải IPv4 hợp lệ, chương trình coi đó là tên miền và in IP chính cùng các IP phụ.
- Nếu DNS không trả về thông tin, chương trình in `Not found information`.
- Nếu số tham số sai, chương trình in cú pháp sử dụng và trả về mã lỗi.

## Biên dịch và chạy trên Linux/OnlineGDB

Tải `resolver.c`, `Makefile` và `CHAY_THU.sh` lên cùng một thư mục, sau đó chạy:

```sh
make
./resolver google.com
./resolver 8.8.8.8
```

Chạy toàn bộ bộ kiểm thử cá nhân hóa:

```sh
sh CHAY_THU.sh
```

Nếu không dùng Makefile:

```sh
gcc -std=c99 -Wall -Wextra -pedantic -O2 resolver.c -o resolver
```

## Biên dịch và chạy trên Windows

Với MinGW/GCC đã được thêm vào PATH, mở terminal tại thư mục `HW2`:

```powershell
mingw32-make
.\resolver.exe google.com
.\resolver.exe 8.8.8.8
```

Sau khi biên dịch, có thể nhấp đúp `CHAY_THU.cmd` để chạy các ca kiểm thử.

## Ca kiểm thử để quay/chụp

DNS thay đổi theo thời gian và mạng đang sử dụng, vì vậy IP hoặc tên trả về có thể khác ví dụ trong PDF.

| Lệnh | Nội dung kiểm tra | Kết quả mong đợi |
|---|---|---|
| `./resolver google.com` | Tên miền tồn tại | Có `Official IP`; có thể có `Alias IP` |
| `./resolver 8.8.8.8` | IPv4 có bản ghi ngược | Có `Official name` |
| `./resolver lequangloi-20235767.invalid` | Tên miền cá nhân hóa không tồn tại | `Not found information` |
| `./resolver 259.20.23.57` | IPv4 sai vì octet lớn hơn 255 | `Not found information` |
| `./resolver 1.2.3` | IPv4 thiếu octet | `Not found information` |
| `./resolver` | Thiếu tham số | Hiện dòng `Usage` |
| `./resolver google.com extra` | Thừa tham số | Hiện dòng `Usage` |

Nên chụp ít nhất hai ảnh: một ảnh chạy `sh CHAY_THU.sh` có dòng tên và MSSV; một ảnh hiển thị `resolver.c` cùng kết quả biên dịch bằng `make`. Nếu quay video, nhập từng lệnh thủ công và mở nhanh mã nguồn để thể hiện đây là bài của bạn.

Thư mục có sẵn `KET_QUA_KIEM_THU.txt` là bản ghi của lần chạy thực tế và `anh_ket_qua_HW2_LeQuangLoi_20235767.png` là ảnh kết quả cá nhân hóa. Nên chạy lại `CHAY_THU.cmd` hoặc `CHAY_THU.sh` và tự chụp thêm một ảnh trong môi trường sẽ trình bày với giảng viên.

## File nộp

Theo PDF, file nộp phải tên là `LeQuangLoi_20235767_HW2.zip` và chứa mã nguồn cùng Makefile. Thư mục chuẩn bị còn kèm script kiểm thử và hướng dẫn để tiện quay/chụp; có thể giữ các file này trong ZIP.
