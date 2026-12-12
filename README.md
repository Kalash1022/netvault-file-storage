# Network Programming Homework (IT4062)

Các bài C về socket, có Makefile và hướng dẫn riêng trong từng thư mục:

| Thư mục | Nội dung |
| --- | --- |
| HW1 | Quản lý tài khoản và ghi log ở CLI |
| HW2 | Phân giải tên miền và địa chỉ IP |
| HW3 | UDP: tách chữ/số và DNS client/server |
| HW4 | TCP: tách chữ/số và truyền file |
| HW5 | TCP: đăng nhập/đăng xuất và khóa tài khoản |
| HW6/Bai1 | TCP đa luồng, mã hóa/giải mã file Caesar |
| HW6/Bai2 | TCP server đa tiến trình bằng fork() trên Linux |
| HW7/Bai1 | TCP truyền file Caesar, server dùng poll() trên Linux |
| HW7/Bai2 | TCP đăng nhập/đăng xuất, server dùng select() trên Linux |
| HW8/Bai1 | TCP non-blocking, tách chữ/số với writev()/readv() |
| HW8/Bai2 | UDP phân giải DNS với signal-driven I/O (SIGIO) |

## Biên dịch

Linux: cài GCC và Make theo hệ điều hành, vào thư mục HW rồi chạy `make`.
Windows: dùng GCC/Make của MinGW-w64, chạy `mingw32-make` hoặc lệnh trong Makefile.
Đọc `HUONG_DAN.md` trong từng HW để biết tham số chạy, giao thức và cách thử.
Git không lưu binary. Các ZIP HW7/HW8 tạo tại máy có kèm binary Linux để chạy qua WSL; xem hướng dẫn từng tuần. Có thể biên dịch lại từ mã nguồn bằng Makefile.
`HW6/Bai2/server.c` cần POSIX/Linux; `server_windows_demo.c` chỉ mô phỏng hành vi
bằng select(), không thay thế bằng chứng kỹ thuật fork().
HW7/Bai1/server.c dùng poll() POSIX và cần Linux/WSL. Xem HW7/HUONG_DAN.md để chạy và chụp Input/Output trên Windows.

## Kiểm tra

Các `verify_hw*.py` dùng Python 3, chạy từ thư mục repository sau khi biên dịch.
Phần lớn script hiện gọi file `.exe` và dành cho Windows. `verify_hw3.py`
còn cần DNS/Internet. verify_hw7_bai1.py cũng cần Linux/WSL. `verify_hw6_bai2_linux.py` là harness cũ cho WSL
docker-desktop; cần sửa cấu hình distro/mount khi dùng trên máy khác.
Các script tạo server tạm trên localhost và dừng server trong finally.

`KET_QUA_*.txt`, PNG và HTML là bằng chứng của lần kiểm tra trước, không phải
kết quả tự động cho mỗi máy mới. Ảnh dựng từ log được ghi rõ trong hướng dẫn.
Các tài khoản/mật khẩu trong account.txt là dữ liệu mẫu bài tập, tuyệt đối
không sử dụng làm tài khoản thật. Caesar là bài tập xử lý byte, không phải
phương pháp bảo mật dữ liệu.

Mã nguồn, hướng dẫn và bằng chứng được lưu; bộ công cụ, browser profiles,
binary và file truyền/đầu ra sinh ra được loại khỏi Git.

HW8 cần Linux/WSL cho readv/writev và SIGIO. Xem HW8/HUONG_DAN.md; kiểm tra bằng python3 verify_hw8.py --skip-build sau khi đã có binary.
## Nhánh lưu trữ

Nhánh [homework](https://github.com/Kalash1022/netvault-file-storage/tree/homework) lưu
bài tập HW1–HW8, hướng dẫn, kết quả kiểm thử và 5 ZIP nộp bài HW7/HW8 hiện có.
Nhánh `main` của cùng repo chỉ chứa dự án NetVault; các tuần bài tập nằm riêng ở nhánh này.

Lấy lại bài tập bằng lệnh:

    git clone --branch homework --single-branch https://github.com/Kalash1022/netvault-file-storage.git network-programming-homework
