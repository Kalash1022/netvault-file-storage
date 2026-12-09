# Giao thức NVP2 của bản gọn

Client kết nối TCP IPv4; không có bước TLS hay chứng chỉ.

## Header 16 byte

Các số dùng big-endian:

| Byte | Nội dung |
| --- | --- |
| 0–3 | Magic ASCII NVP2 |
| 4–5 | Opcode unsigned 16 bit |
| 6–7 | Status unsigned 16 bit, request = 0 |
| 8–15 | Độ dài payload unsigned 64 bit |

Phản hồi đặt bit 0x8000 của opcode. Mỗi frame tối đa 1 MiB. Chương trình lặp recv/send cho tới đủ byte vì TCP không giữ ranh giới thông điệp.

STRING là độ dài 4 byte + đúng số byte UTF-8, không kèm NUL. Phản hồi thông thường là JSON; DATA chứa byte nhị phân.

## Các lệnh

| Mã | Lệnh | Payload request |
| --- | --- | --- |
| 1 | HELLO | Rỗng |
| 2 | REGISTER | STRING username + STRING password |
| 3 | LOGIN | STRING username + STRING password |
| 4 | LOGOUT | Rỗng |
| 5 | LIST | STRING path |
| 6 | MKDIR | STRING path |
| 7 | DELETE | STRING path |
| 8 | RENAME | STRING source + STRING destination |
| 9 | PUT | STRING path + kích thước 8 byte + overwrite 1 byte (0/1) |
| 10 | DATA | Dữ liệu, tối đa 65536 byte |
| 11 | COMMIT | Rỗng |
| 12 | ABORT | Rỗng; client dùng để dọn upload khi có lỗi I/O |
| 13 | GET | STRING path |
| 14 | END | Chỉ là phản hồi kết thúc download, JSON size |

HELLO trả server=NetVaultSimple, protocol=2, transport=tcp và max_file_bytes=104857600.

Upload: PUT → OK → từng DATA/ACK → COMMIT/OK. Download: GET/JSON size → chuỗi DATA → END/JSON size.

Trước đăng nhập chỉ HELLO/REGISTER/LOGIN được dùng. Trong một upload chỉ DATA/COMMIT/ABORT được dùng. GUI không có nút hủy, nhưng ABORT vẫn là lệnh nội bộ để dọn khi một lượt upload gặp lỗi.

## Status

| Mã | Ý nghĩa |
| --- | --- |
| 0 | OK |
| 1 | Dữ liệu không hợp lệ |
| 2 | Chưa đăng nhập hoặc đăng nhập sai |
| 3 | Đường dẫn không được phép |
| 4 | Không tìm thấy |
| 5 | Trùng tên hoặc thư mục chưa rỗng |
| 6 | Vượt giới hạn |
| 7 | Lỗi I/O |
| 8 | Sai kích thước file |
| 9 | Đang có lượt truyền chưa hoàn tất |

Magic NVP1 của bản TLS cũ bị từ chối. Hai bản không dùng chung giao thức mạng.
