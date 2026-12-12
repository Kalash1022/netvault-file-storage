# HW7 Bài 2 – Lê Quang Lợi – 20235767

Ứng dụng C đăng nhập/đăng xuất qua TCP. Server thực sự dùng select() POSIX với socket không chặn và hàng đợi phản hồi riêng, phục vụ tối đa 64 kết nối trong một tiến trình.

## Chạy trên máy Windows hiện tại

Giải nén toàn bộ ZIP rồi mở CHAY_THU_BAI2.cmd trong HW7. Script mở server/client Linux qua WSL docker-desktop.

1. Chọn 1.
2. Nhập User ID: LeQuangLoi20235767.
3. Nhập Password: Loi20235767.
4. Client báo Login successful.
5. Mở Bai2/MO_CLIENT_THU_HAI.cmd, đăng nhập cùng tài khoản. Client thứ hai cũng thành công.
6. Ở client thứ nhất, chọn 1 để đăng nhập lại: báo đã đăng nhập. Chọn 2 để đăng xuất; client thứ hai vẫn giữ phiên đăng nhập.
7. Chọn 3 để thoát. Dừng server bằng Ctrl+C.

Nếu chạy thử nhiều lần và cổng đang được dùng, đóng server cũ trước. Server tương tác dùng cổng 15773; demo chụp ảnh dùng 15774.

## Tài khoản mẫu trong Bai2/account.txt

~~~~text
LeQuangLoi20235767 Loi20235767 1
demo20235767 demo123 1
reset20235767 reset123 1
locked20235767 locked123 0
~~~~

Mỗi dòng là UserID Password Status. Status 1 đang hoạt động, 0 bị khóa. Các trường không chứa khoảng trắng và dài tối đa 63 ký tự.

Để kiểm tra khóa, dùng demo20235767 và nhập mật khẩu sai 4 lần. Ba lần đầu báo Wrong password (1/4, 2/4, 3/4); lần thứ tư báo Account is locked. Đăng nhập lại bằng demo123 vẫn bị từ chối; dòng tài khoản được ghi thành demo20235767 demo123 0.

“Quá 3 lần” trong đề được thực hiện là lần sai thứ 4. Lần sai được cộng theo tài khoản trên tất cả client trong phiên chạy server. Đăng nhập đúng trước khi bị khóa đặt số lần sai về 0. Khởi động lại server đặt lại số lần sai chưa dẫn đến khóa; Status=0 đã ghi vẫn được giữ. Các phiên đã đăng nhập không bị đăng xuất cưỡng bức khi tài khoản bị khóa sau đó; những yêu cầu đăng nhập mới bị từ chối.

Muốn thử lại, dừng server, sửa riêng dòng demo20235767 về Status=1 rồi khởi động server. Không sửa account.txt trong lúc server đang chạy vì dữ liệu được đọc lúc khởi động.

## Demo và ảnh chụp

Mở CHUP_ANH_BAI2.cmd. Demo chạy server thật cùng hai client thật, cho hai cửa sổ dùng cùng tài khoản, thử đăng nhập lại khi đang có phiên và khóa tài khoản sau 4 lần sai. Sau đó demo in nội dung account.txt và log server. Demo dùng bản sao tài khoản trong thư mục tạm để không đổi account.txt mẫu.

Ảnh anh_HW7_Bai2_LeQuangLoi_20235767.png chụp chính cửa sổ demo này. Đầu vào được script cung cấp tự động; phần phản hồi và log lấy từ chương trình chạy thật. Bạn có thể chạy lại và chụp bằng Win+Shift+S.

## Biên dịch và chạy trên Linux

Vào thư mục Bai2:

~~~~sh
make
./server 5500
~~~~

Mở terminal khác trong Bai2:

~~~~sh
./client 127.0.0.1 5500
~~~~

Mở thêm terminal và chạy cùng lệnh client để thử nhiều cửa sổ. Có thể chạy sh CHAY_THU.sh để mở server nền và client cùng một terminal.

Makefile dùng gcc, chuẩn C99. File server/client Linux x86_64 đi kèm được biên dịch tĩnh bằng TCC 0.9.28rc + musl, đã kiểm tra trên WSL Docker Desktop. Nếu giải nén trên Linux làm mất quyền chạy, thực hiện chmod +x server client. Tên file thực thi đúng theo đề là server và client.

## Giao thức ứng dụng

Đề không ấn định định dạng thông điệp Bài 2. Bản này dùng UTF-8/ASCII, mỗi lệnh và mỗi phản hồi kết thúc bằng LF:

- Server chào: OK CONNECTED.
- Client gửi LOGIN UserID Password; server trả OK LOGIN UserID, hoặc ERR WRONG_PASSWORD n/4, ERR ACCOUNT_LOCKED, ERR ACCOUNT_NOT_FOUND, ERR ALREADY_LOGGED_IN.
- Client gửi LOGOUT; server trả OK LOGOUT hoặc ERR NOT_LOGGED_IN.
- Client gửi QUIT; server trả OK BYE rồi đóng kết nối.
- Cú pháp sai: ERR BAD_REQUEST. Ghi trạng thái khóa thất bại: ERR SERVER_STORAGE.

Server ghép các đoạn TCP, tách nhiều lệnh chung một lần nhận, giới hạn dòng 255 byte và loại dòng có byte NUL. Socket không chặn và select() theo dõi cả đọc lẫn ghi, nên client gửi lệnh chưa hoàn tất hoặc chậm đọc không làm vòng lặp chờ trên socket đó. Khi đầy hàng đợi phản hồi, server đóng kết nối tương ứng để giữ bộ nhớ giới hạn.

Tài khoản bị khóa được lưu bằng file tạm + fflush/fsync + rename để account.txt không bị ghi dở. Các thao tác tài khoản được thực hiện trong một vòng lặp server, nên các lần sai giữa nhiều client không ghi đè nhau.

## Kiểm tra tự động

Từ thư mục gốc repo hoặc thư mục giải nén ZIP:

~~~~sh
python3 verify_hw7_bai2.py
~~~~

Nếu đã có các file Linux đi kèm và không có gcc/Make:

~~~~sh
python3 verify_hw7_bai2.py --skip-build
~~~~

Kiểm tra chạy trong Linux/Python 3, dùng thư mục và tài khoản tạm. Log chạy thật nằm ở KET_QUA_BAI2.txt, gồm đăng nhập/đăng xuất, hai client cùng tài khoản, mỗi client một phiên, 8 client đồng thời, chia/gộp lệnh TCP, lệnh sai, khóa lần thứ tư và giữ khóa sau khi khởi động lại.

## ZIP nộp Bài 2

LeQuangLoi_20235767_HW7_Bai2.zip chứa HW7/Bai2, hướng dẫn này, ảnh chụp, HTML xem kết quả, log và verify_hw7_bai2.py. Bài 1 đã nộp trước nằm trong ZIP HW7 cũ.
