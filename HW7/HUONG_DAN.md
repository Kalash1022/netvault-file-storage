# IT4062 – Bài tập tuần 7: Bài 1

**Lê Quang Lợi – MSSV 20235767**

Ứng dụng C mã hóa và giải mã file Caesar qua TCP. Server dùng poll() với socket không chặn để phục vụ nhiều client trong một tiến trình. Bài 2 được bổ sung ở Bai2; xem [hướng dẫn Bài 2](HUONG_DAN_BAI2.md). ZIP Bài 2 riêng có hậu tố HW7_Bai2.zip.

## Các file

- Bai1/server.c: server TCP dùng poll().
- Bai1/client.c: client nhập chức năng, khóa và đường dẫn file.
- Bai1/protocol.h: đóng gói thông điệp, đọc/ghi TCP và Caesar.
- Bai1/Makefile và Makefile: biên dịch ra đúng hai tên server và client.
- Bai1/mau_LeQuangLoi_20235767.txt: file mẫu mang dấu ấn cá nhân.
- KET_QUA_BAI1.txt: log chạy thật của 12 nhóm kiểm tra tích hợp.
- anh_HW7_Bai1_LeQuangLoi_20235767.png: ảnh chụp cửa sổ CMD chạy demo thật qua WSL.
- ANH_BAI1.html: xem ảnh và log trong trình duyệt.
- CHAY_THU_BAI1.cmd: mở server và client tương tác trên máy Windows này.
- CHUP_ANH_BAI1.cmd: chạy tự động mã hóa/giải mã để hiển thị Input/Output cho bạn chụp lại.

## Chạy ngay trên máy Windows này

Giải nén toàn bộ ZIP rồi mở CHAY_THU_BAI1.cmd. Script mở server trên cổng 15771 và client qua WSL docker-desktop, tương tự cách bạn chạy HW6 Bài 2. Các file server/client Linux x86_64 đã biên dịch tĩnh được đặt trong Bai1 để chạy ngay.

Tại cửa sổ client, nhập lần lượt:

~~~~text
1
3
mau_LeQuangLoi_20235767.txt
~~~~

Kết quả được lưu trong output/mau_LeQuangLoi_20235767.txt.enc. Tiếp tục giải mã:

~~~~text
2
3
output/mau_LeQuangLoi_20235767.txt.enc
~~~~

Client tạo file output/mau_LeQuangLoi_20235767.txt.enc.dec có nội dung trùng file gốc. Chọn 3 để thoát; dùng Ctrl+C ở cửa sổ server để dừng server.

Nếu đã có file kết quả, client tạo thêm hậu tố _1, _2... để tránh ghi đè. Khi giải mã, nhập đúng đường dẫn Output vừa được client in.

Trong client Linux, dùng đường dẫn tương đối như ví dụ trên. Với file ở thư mục Windows khác, nhập đường dẫn Linux của WSL. Chẳng hạn Docker Desktop dùng /mnt/host/d/... cho ổ D:, Ubuntu WSL thường dùng /mnt/d/....

## Chạy demo và chụp ảnh

Mở CHUP_ANH_BAI1.cmd. Script chạy server/client thật, tự nhập chức năng, khóa 3 và file mẫu. Màn hình hiển thị dữ liệu gốc, dữ liệu mã hóa, dữ liệu giải mã, kiểm tra trùng từng byte và log server. Cổng demo là 15772; sau khi demo xong server tự dừng và xóa file thử.

Ảnh PNG đi kèm được chụp từ chính cửa sổ demo này, với tên và MSSV của bạn. Đây là ảnh chụp màn hình chương trình chạy, đầu vào được script cung cấp tự động. Bạn có thể chạy lại và dùng Win+Shift+S để chụp thêm.

Ví dụ với khóa 3:

~~~~text
Gốc:     Le Quang Loi 20235767: Hello, Zebra! XYZ abc xyz.
Mã hóa:  Oh Txdqj Orl 20235767: Khoor, Cheud! ABC def abc.
Giải mã: Le Quang Loi 20235767: Hello, Zebra! XYZ abc xyz.
~~~~

## Biên dịch bằng GCC trên Linux

Trong thư mục HW7:

~~~~sh
make
~~~~

Hoặc trong HW7/Bai1:

~~~~sh
make
./server 5500
~~~~

Mở terminal thứ hai trong HW7/Bai1:

~~~~sh
./client 127.0.0.1 5500
~~~~

Nếu không dùng Make, biên dịch trực tiếp:

~~~~sh
gcc -std=c99 -Wall -Wextra -Wpedantic -O2 server.c -o server
gcc -std=c99 -Wall -Wextra -Wpedantic -O2 client.c -o client
~~~~

Cũng có thể chạy sh CHAY_THU.sh trong Bai1. Script biên dịch lại nếu có GCC/Make; nếu chưa có thì dùng hai file Linux đã đi kèm. Nếu giải nén trên Linux làm mất quyền chạy, thực hiện chmod +x server client trước.

Hai file chạy sẵn đi kèm đã được biên dịch bằng TCC 0.9.28rc với thư viện musl tĩnh, rồi kiểm tra trong WSL Docker Desktop/Linux. Makefile dùng GCC để biên dịch lại từ mã nguồn trên môi trường học. Chương trình thực sự gọi poll() POSIX và cần Linux/WSL.

## Giao thức theo đề

Header có đúng 3 byte: opcode 1 byte, Length 2 byte theo thứ tự byte mạng, sau đó là đúng Length byte payload.

- Opcode 0: mã hóa; opcode 1: giải mã. Payload chứa khóa dạng chữ số ASCII 0–25.
- Opcode 2, Length > 0: dữ liệu file. Length nhận từ mạng có thể từ 1 đến 65535; client/server chia khối gửi thông thường thành 8192 byte.
- Opcode 2, Length = 0: kết thúc lượt truyền file.
- Opcode 3, Length = 0: báo lỗi.

Client gửi yêu cầu và file lên, sau đó chờ kết quả. Server lưu dữ liệu vào thư mục chung server_files bằng mkstemp() để tránh trùng tên giữa các client; tạo file kết quả rồi gửi trả và xóa cả hai file tạm. Mỗi lượt client mở một kết nối TCP, truyền một file, nhận xong kết quả rồi đóng kết nối; menu cho phép tiếp tục một lượt mới.

Caesar dịch chữ cái Latin A-Z và a-z theo modulo 26. Chữ số, dấu câu và các byte khác được giữ nguyên. Khóa, cách biểu diễn và quy tắc này được dùng thống nhất ở hai phía.

## Các kiểm tra đã chạy

12 nhóm kiểm tra đều đạt: mã hóa với header chia từng byte, giải mã, file rỗng, file nhị phân 204800 byte, một frame đủ 65535 byte, client dừng giữa header, client chậm đọc kết quả, 8 client đồng thời, opcode sai, khóa sai, client tương tác và xóa file tạm.

Các dòng failed or disconnected trong log server tương ứng với các ca cố ý gửi opcode/khóa sai hoặc ngắt kết nối. Chúng được dùng để kiểm tra phản hồi lỗi và phục vụ các client còn lại.

Từ thư mục gốc repo hoặc thư mục giải nén ZIP, chạy:

~~~~sh
python3 verify_hw7_bai1.py
~~~~

Script mặc định gọi make trước khi kiểm tra. Nếu đã có hai file Linux được biên dịch:

~~~~sh
python3 verify_hw7_bai1.py --skip-build
~~~~

Script kiểm tra chạy trong Linux, cần Python 3. Các file thử và server do script tạo sẽ được dọn khi hoàn tất.

## Nộp bài

File LeQuangLoi_20235767_HW7.zip chứa HW7 (Bài 1), ảnh chụp, log và script kiểm tra. Mã nguồn, Makefile và dữ liệu mẫu nằm trong Bai1.
