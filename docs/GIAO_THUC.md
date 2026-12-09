# Giao thức NetVault v1

## Kết nối và framing

Client kết nối TCP IPv4 đến server, thực hiện TLS với chứng chỉ server, sau đó mới gửi frame. Server hỗ trợ TLS từ 1.2. Mỗi kết nối giữ một phiên đăng nhập; không gửi session token trong đường dẫn hoặc tên file.

Mỗi frame có header 16 byte, các số theo big-endian:

| Offset | Kích thước | Nội dung |
| --- | --- | --- |
| 0 | 4 | Magic ASCII `NVP1` |
| 4 | 2 | Opcode, unsigned 16 bit |
| 6 | 2 | Status, unsigned 16 bit; request luôn bằng 0 |
| 8 | 8 | Độ dài payload, unsigned 64 bit |
| 16 | N | Payload |

Response đặt bit `0x8000` của opcode. Payload của một frame không quá 1 MiB; dữ liệu file mỗi frame không quá 65536 byte. Đọc/ghi lặp cho đến đủ số byte, vì một lần đọc TCP/TLS có thể chỉ nhận một phần frame hoặc dữ liệu của các frame được gộp.

`STRING` = độ dài 4 byte unsigned big-endian + đúng số byte UTF-8, không kèm NUL. Chuỗi không được chứa NUL hoặc UTF-8 sai. `U64` = 8 byte big-endian. Phản hồi thông thường là object JSON UTF-8. Chỉ frame DATA có payload nhị phân thô.

## Các lệnh

| Opcode | Tên | Request payload | Response thành công |
| --- | --- | --- | --- |
| 1 | HELLO | Rỗng | Server, protocol, TLS, max_file_bytes |
| 2 | REGISTER | STRING username + STRING password | `{"message":"OK"}` |
| 3 | LOGIN | STRING username + STRING password | OK; lưu user trong phiên |
| 4 | LOGOUT | Rỗng | OK; xóa user khỏi phiên |
| 5 | LIST | STRING path | path và mảng entries |
| 6 | MKDIR | STRING path | OK |
| 7 | DELETE | STRING path | OK; chỉ xóa thư mục rỗng |
| 8 | RENAME | STRING source + STRING destination | OK; không ghi đè đích |
| 9 | PUT | STRING path + U64 size + 32 byte SHA-256 + 1 byte overwrite (0/1) | OK nếu sẵn sàng nhận |
| 10 | DATA | Tối đa 65536 byte dữ liệu | Upload: ACK JSON OK; download: dữ liệu từ server |
| 11 | COMMIT | Rỗng | OK sau khi kiểm tra kích thước/hash và công bố file |
| 12 | ABORT | Rỗng | OK; loại bỏ upload tạm |
| 13 | GET | STRING path | JSON size, sau đó DATA và END |
| 14 | END | Không có request tương ứng | Download kết thúc bằng JSON size + sha256 |

Trước khi đăng nhập chỉ HELLO, REGISTER, LOGIN được dùng. Không đăng nhập lại bằng tài khoản khác trong cùng phiên đang đăng nhập. Khi có upload mở, chỉ DATA, COMMIT và ABORT được chấp nhận; lệnh khác trả BUSY. Một kết nối chỉ chạy một thao tác tại một thời điểm; mở nhiều kết nối để làm đồng thời.

LIST trả về:

```json
{"path":"/BaoCao","entries":[{"name":"note.txt","type":"file","size":259,"modified":1796790000}]}
```

`modified` là Unix timestamp; thời gian hiển thị phụ thuộc múi giờ của client. Các giá trị trong ví dụ minh họa cấu trúc, không phải kết quả kiểm thử.

## Upload

```mermaid
sequenceDiagram
    participant G as GUI/Python
    participant S as Server/C
    G->>S: PUT(path, size, sha256, overwrite)
    S-->>G: OK hoặc lỗi
    loop Từng khối 64 KiB
        G->>S: DATA(bytes)
        S-->>G: ACK OK hoặc lỗi
    end
    G->>S: COMMIT
    S->>S: So kích thước/hash, fsync, kiểm tra lại đường dẫn
    S->>S: renameat từ vùng tạm vào thư mục của user
    S-->>G: OK hoặc lỗi
```

Client tính hash từ file đang mở, tua lại rồi truyền. Server ghi `data/transfers/upload-<random>`, tính hash độc lập. Sai kích thước/hash, hủy hoặc mất kết nối thì xóa file tạm. Chỉ COMMIT thành công mới làm file xuất hiện tại đường dẫn đích. Đích được kiểm tra lại lúc COMMIT để xử lý thay đổi thư mục hoặc upload đồng thời.

## Download

Server mở file thuộc tài khoản, gửi GET/OK với kích thước, gửi chuỗi DATA rồi END/OK với kích thước và SHA-256 đã tính khi đọc. Client ghi file tạm cạnh vị trí lưu, kiểm tra số byte/hash, rồi mới công bố file cuối. Nếu hủy hoặc sai dữ liệu thì xóa file tạm và đóng kết nối để không tái sử dụng một luồng còn frame chưa đọc.

## Mã trạng thái

| Status | Ý nghĩa |
| --- | --- |
| 0 | Thành công |
| 1 | Request hoặc định dạng tài khoản không hợp lệ |
| 2 | Chưa đăng nhập hoặc đăng nhập sai |
| 3 | Không có quyền / đường dẫn sai / symlink |
| 4 | Không tìm thấy |
| 5 | Trùng tên, thư mục chưa rỗng hoặc phiên đã đăng nhập |
| 6 | Vượt giới hạn |
| 7 | Lỗi I/O, lưu trữ hoặc xử lý nội bộ |
| 8 | Kích thước/SHA-256 không khớp |
| 9 | Đang có upload chưa hoàn tất |

Frame có magic sai hoặc khai báo payload trên 1 MiB làm server đóng kết nối. Không cố tiếp tục đọc một frame không đáng tin cậy. Mỗi client có socket riêng; lỗi một kết nối không làm dừng server.
