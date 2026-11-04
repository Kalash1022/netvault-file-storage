# Bài 2 (tùy chọn): Thiết kế giao thức upload/download file trên UDP

**Lê Quang Lợi – 20235767 – IT4062 HW5**

## 1. Mục tiêu và mô hình

UDP không bảo đảm gói tin đến nơi, đúng thứ tự hoặc chỉ đến một lần. Ứng dụng phải tự xử lý các việc đó để file nhận được giống hệt file gốc. Một server lắng nghe trên một cổng UDP; nhiều client có thể truyền file đồng thời. Mỗi phiên được nhận diện bởi cặp `(IP client, cổng client, session_id)`. `session_id` là số ngẫu nhiên 64 bit do client chọn, tránh nhầm gói của phiên cũ.

Giao thức dùng hai thao tác: `UPLOAD` và `DOWNLOAD`. Tên file chỉ được phép là tên cơ sở, không chứa `/`, `\`, `..`, ký tự điều khiển; server lưu trong thư mục cấu hình sẵn. Tên trùng được trả lỗi, không ghi đè file cũ.

## 2. Định dạng gói

Các số nguyên được mã hóa theo thứ tự byte mạng (big endian). Header cố định dài 28 byte:

| Trường | Độ dài | Ý nghĩa |
|---|---:|---|
| `magic` | 4 byte | `H5UP`, loại bỏ gói không thuộc giao thức |
| `version` | 1 byte | Giá trị `1` |
| `type` | 1 byte | `OPEN=1`, `ACCEPT=2`, `DATA=3`, `ACK=4`, `FIN=5`, `FIN_ACK=6`, `ERROR=7`, `RESUME=8` |
| `flags` | 2 byte | Dự phòng, bằng 0 ở phiên bản 1 |
| `session_id` | 8 byte | Mã phiên |
| `seq` | 4 byte | Số thứ tự khối dữ liệu (bắt đầu từ 0) |
| `payload_len` | 2 byte | Số byte dữ liệu theo sau header, tối đa 1200 |
| `window` | 2 byte | Số khối receiver còn có thể nhận |
| `checksum` | 4 byte | CRC32 của header với trường này đặt 0, ghép payload |

`OPEN` chứa: `operation(1 byte)`, `filename_len(2 byte)`, `filename`, `file_size(8 byte)`, `sha256(32 byte)`. Với download, client chưa biết kích thước/hash nên đặt hai trường này bằng 0; server gửi thông tin thật trong `ACCEPT`. Kích thước dữ liệu tối đa 1200 byte để giảm nguy cơ phân mảnh IP.

`ERROR` chứa mã lỗi (`NOT_FOUND`, `ALREADY_EXISTS`, `INVALID_NAME`, `NO_SPACE`, `BAD_CHECKSUM`, `TIMEOUT`) và thông báo dễ đọc. `ACCEPT` chứa kích thước cửa sổ ban đầu cùng `resume_offset` nếu tiếp tục truyền dở.

## 3. Bắt đầu phiên

Upload: client gửi `OPEN(UPLOAD, tên, kích thước, SHA-256)`. Server kiểm tra tên, dung lượng và file trùng; tạo file tạm `<session_id>.part`, trả `ACCEPT`. Chỉ sau `ACCEPT` client mới gửi dữ liệu. Download: client gửi `OPEN(DOWNLOAD, tên)`; server tìm file, trả `ACCEPT` kèm kích thước/hash, rồi gửi dữ liệu.

Mọi `OPEN`/`ACCEPT` được truyền lại nếu hết thời gian chờ. Server nhận `OPEN` lặp với cùng session thì gửi lại `ACCEPT` cũ, không tạo hai file. Nếu cùng session nhưng thông số khác, trả `ERROR`.

## 4. Truyền dữ liệu tin cậy

File chia thành các khối tối đa 1200 byte; `seq` là thứ tự khối. Sender giữ cửa sổ tối đa 32 khối chưa được xác nhận. Receiver ghi mỗi khối đúng vị trí `seq × 1200` trong file tạm, đánh dấu khối đã nhận và gửi `ACK` chứa số thứ tự khối. Khối trùng chỉ được xác nhận lại, không ghi hai lần. Khối đến lệch thứ tự vẫn có thể ghi vào đúng vị trí, nhưng `FIN` chỉ được chấp nhận khi đủ tất cả khối.

Sender lưu thời điểm gửi từng khối. Nếu một khối không có `ACK` sau thời gian chờ (ban đầu 500 ms, điều chỉnh theo RTT), sender gửi lại khối đó. Sau 10 lần gửi lại không thành công, phiên kết thúc với `TIMEOUT`. `window=0` báo receiver đang đầy bộ đệm; sender tạm dừng và gửi gói thăm dò định kỳ. Để tránh làm nghẽn mạng, cửa sổ gửi khởi đầu 4 khối, tăng dần khi nhận ACK đều và giảm một nửa khi có timeout.

Vì ACK cũng có thể mất, receiver phải trả lại ACK cho gói DATA trùng. Header và payload được CRC32 để phát hiện gói hỏng; gói sai CRC bị bỏ, sender sẽ gửi lại khi timeout.

## 5. Hoàn tất và kiểm tra file

Sau khi mọi DATA được ACK, sender gửi `FIN` chứa tổng số khối và SHA-256 toàn file. Receiver chỉ hoàn tất khi đã có đủ khối, kích thước chính xác và SHA-256 khớp. Server flush/đóng file tạm rồi đổi tên nguyên tử thành tên thật; client download cũng làm tương tự vào thư mục tải. Receiver trả `FIN_ACK`. Sender gửi lại FIN nếu mất FIN_ACK; receiver giữ trạng thái phiên thêm một khoảng ngắn để trả lại FIN_ACK khi nhận FIN lặp. Nếu hash không khớp, xóa hoặc giữ file tạm để truyền lại theo chính sách, trả `BAD_CHECKSUM`; không công bố file như đã hoàn tất.

## 6. Tiếp tục, giới hạn và an toàn

`RESUME` chứa tên file, kích thước, hash và `session_id` cũ. Server trả các khoảng khối đã nhận; sender chỉ gửi phần còn thiếu. File tạm hết hạn sau 24 giờ để tránh chiếm dung lượng. Server giới hạn số phiên, kích thước file tối đa, số gói/giây và dung lượng đĩa; không chấp nhận tên đường dẫn nhằm tránh ghi ra ngoài thư mục. Với dữ liệu nhạy cảm, cần thêm xác thực và mã hóa ở tầng ứng dụng (ví dụ dùng thư viện bảo mật chuẩn) vì UDP thường không mã hóa.

## 7. Kịch bản kiểm thử đề xuất

1. Upload rồi download file 0 byte, file văn bản và file nhị phân 100 MB; so SHA-256 đầu/cuối.
2. Gửi lại cùng tên file: nhận `ALREADY_EXISTS`, file server không đổi.
3. Mô phỏng mất 10% gói, đảo thứ tự 20% gói và lặp gói; file cuối vẫn khớp SHA-256.
4. Mất ACK và FIN_ACK; sender gửi lại, server không tạo file trùng.
5. Dừng client giữa chừng rồi RESUME; chỉ truyền phần thiếu.
6. Gửi tên `../secret`, gói sai CRC, session_id sai và file quá lớn; server từ chối hoặc bỏ gói, không tạo file ngoài thư mục.

Đây là **bản thiết kế giao thức** theo yêu cầu Bài 2 của PDF. Phần chạy được của HW5 nằm ở Bài 1; Bài 2 chưa có chương trình UDP để biên dịch và chạy.
