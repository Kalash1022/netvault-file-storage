# IT4062 – Bài tập tuần 8

**Lê Quang Lợi – MSSV 20235767**

Có hai bài C theo HW8.pdf: Bài 1 TCP non-blocking + writev/readv; Bài 2 UDP signal-driven I/O (SIGIO). Mỗi bài có server.c, client.c, Makefile, hai file Linux chạy sẵn, script chạy tương tác và demo.

## Chạy ngay trên máy Windows này

Giải nén TOÀN BỘ ZIP, sau đó mở trong HW8:

- CHAY_THU_BAI1.cmd: mở server và client Bài 1.
- CHAY_THU_BAI2.cmd: mở server và client Bài 2.
- CHUP_ANH_BAI1.cmd / CHUP_ANH_BAI2.cmd: chạy demo thật để chụp Input/Output.

Các .cmd gọi WSL docker-desktop đã có trên máy. Bấm Enter trên dòng trống để thoát client; Ctrl+C để dừng cửa sổ server. Đóng server cũ trước khi chạy lại nếu cổng đang được dùng.

Bài 1 dùng cổng 15811; Bài 2 dùng 15812. Hai demo dùng 15813 và 15814 rồi tự dừng server khi xong. Có thể mở thêm Bai1/MO_CLIENT.cmd để thử nhiều kết nối TCP.

## Bài 1: TCP non-blocking, writev/readv

Client và server đều đặt O_NONBLOCK. Client kết nối non-blocking bằng EINPROGRESS, đợi socket sẵn sàng và kiểm tra SO_ERROR. Server phục vụ tối đa 64 kết nối bằng poll() và giữ trạng thái riêng cho từng kết nối. poll() chỉ dùng để đợi readiness; socket vẫn thực sự không chặn.

Nhập lần lượt từng dòng ở client:

~~~~text
1ab23c
123
abc
123abc#
LeQuangLoi20235767
~~~~

Kết quả tương ứng:

~~~~text
123
abc

123

abc

Error

20235767
LeQuangLoi
~~~~

Chỉ nhận chữ ASCII A-Z/a-z và chữ số 0-9, giữ thứ tự xuất hiện. Khoảng trắng, ký tự đặc biệt, byte NUL hoặc chữ có dấu trả Error. Chuỗi rỗng kết thúc client. Giới hạn chuỗi 4096 byte.

Đề không ấn định framing cho TCP; bản này dùng:

- Request: Length 2 byte big-endian + đúng Length byte dữ liệu. Length 0 đóng kết nối.
- Response: Status 1 byte (0 OK, 1 lỗi), độ dài xâu số 2 byte, độ dài xâu chữ 2 byte, rồi xâu số và xâu chữ. Độ dài cũng big-endian.
- Server gọi writev() trên ba iovec (header, xâu số, xâu chữ) để gửi cả hai xâu trong cùng thao tác.
- Client đọc header trước để biết kích thước, sau đó dùng readv() với hai iovec nhận hai xâu. Nếu một xâu rỗng thì bỏ vector rỗng.
- Sau partial I/O/EAGAIN/EINTR, chương trình cập nhật offset/vector và chờ readiness trước khi tiếp tục. TCP không bảo đảm một writev tương ứng một readv.

## Bài 2: UDP signal-driven I/O

Cả server và client cấu hình F_SETOWN=getpid(), O_NONBLOCK|O_ASYNC và bắt SIGIO. Hàm bắt tín hiệu chỉ đặt cờ sig_atomic_t; recvfrom/sendto và các hàm DNS thực hiện trong vòng lặp chính. Đợi bằng pselect() không có fd_set, chỉ tạm mở chặn SIGIO; việc block/unblock được thực hiện để tránh bỏ lỡ thông báo giữa kiểm tra và ngủ.

Server đọc các datagram đến EAGAIN vì một SIGIO có thể đại diện nhiều gói. Client dùng connect() UDP để chỉ trao đổi với server đã chọn; chờ phản hồi tối đa 10 giây, rồi thoát nếu mất kết nối/timeout.

Mỗi datagram request chứa nguyên chuỗi tên miền/IPv4 (không kèm NUL); mỗi datagram response chứa kết quả dạng văn bản. Chuỗi tối đa 253 byte, không có khoảng trắng.

Thử từng dòng:

~~~~text
google.com
127.0.0.1
126.58.99.199
lequangloi20235767.invalid
259.12.34.12
~~~~

- Tên miền trả Official IP; nếu có thêm IPv4 khác thì hiện Alias IP và loại trùng.
- IPv4 hợp lệ tra PTR và trả Official name; Alias name chỉ hiện khi resolver cung cấp.
- Không có bản ghi: Not found information.
- IPv4 thiếu octet, sai giới hạn hoặc sai cú pháp: IP Address is invalid.

DNS thực tế thay đổi theo thời gian và mạng. Log đi kèm ghi kết quả chạy thật, không ép giống các IP/PTR cũ trong PDF. localhost/127.0.0.1 được phân giải bằng hệ thống qua /etc/hosts; tên .invalid dùng để thử không tìm thấy.

Bộ kiểm tra còn có một tên lequangloi20235767.test được ánh xạ tới 203.0.113.76 và .77 CHỈ trong /etc/hosts của môi trường kiểm thử tạm. Log ghi TEST FIXTURE ONLY cho ca này. Nó dùng để kiểm tra danh sách nhiều IP, không phải tên miền công khai; không cần hoặc nên thêm tên đó vào hosts của máy khi chạy bình thường. Ảnh demo chỉ dùng resolver thật của WSL, không dùng fixture.

Các hàm resolver DNS đồng bộ có thể mất thời gian khi mạng lỗi; server UDP này xử lý từng truy vấn và không tạo worker DNS. UDP không bảo đảm giao hàng; nếu timeout hãy kiểm tra mạng/server rồi chạy client lại.

## Biên dịch trên Linux

Trong HW8 chạy make để biên dịch cả hai bài, hoặc vào từng Bai1/Bai2 và chạy make:

~~~~sh
make
./server 5500
~~~~

Terminal thứ hai trong cùng Bai1/Bai2:

~~~~sh
./client 127.0.0.1 5500
~~~~

Có thể chạy sh CHAY_THU.sh trong từng bài. Script biên dịch lại nếu có gcc/Make, nếu chưa có thì dùng hai file chạy sẵn.

Makefile dùng GCC với C99, -Wall -Wextra -Wpedantic. Các binary Linux x86_64 đi kèm đã biên dịch tĩnh bằng TCC 0.9.28rc + musl và chạy trong WSL/Linux. Nếu giải nén trên Linux mất quyền thực thi: chmod +x server client. Các API SIGIO/readv/writev của bài này cần Linux/WSL.

## Kiểm tra và bằng chứng

Từ gốc repo hoặc thư mục giải nén ZIP:

~~~~sh
python3 verify_hw8.py
~~~~

Nếu dùng file Linux đã có:

~~~~sh
python3 verify_hw8.py --skip-build
python3 verify_hw8.py --skip-build --exercise 1
python3 verify_hw8.py --skip-build --exercise 2 --live-dns
~~~~

Kiểm tra Python 3 chạy trong Linux. Mặc định dùng localhost và dữ liệu lỗi; thêm --live-dns để ghi kết quả DNS Internet. --fixture chỉ dành cho môi trường kiểm thử có sẵn hai dòng hosts tạm mô tả ở trên.

KET_QUA_BAI1.txt có 10 nhóm PASS: ví dụ PDF, ký tự sai, chuỗi tối đa, TCP chia/gộp, 8 client, client chậm đọc, length sai và readv chia từng byte.
KET_QUA_BAI2.txt có 10 nhóm PASS trong lần kiểm tra kèm fixture + DNS thật: IPv4 sai, phân giải hệ thống, datagram lỗi, nhiều client, thức dậy SIGIO, nhiều IP, client thật và truy vấn Internet.

Ảnh PNG là ảnh chụp thật cửa sổ demo .cmd của từng bài, có tên/MSSV. Script tự cung cấp input, chạy server/client thật và trích phần kết quả từ log. HTML ANH_BAI1/ANH_BAI2 cho xem ảnh cùng log đầy đủ.

File nộp: LeQuangLoi_20235767_HW8.zip. ZIP chứa cả Bài 1 và Bài 2.
