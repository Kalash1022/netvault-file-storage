# Thiết kế dự án NetVault

## Mục tiêu và phạm vi

Ứng dụng lưu trữ file cá nhân theo mô hình client/server. Người dùng đăng ký tài khoản, đăng nhập, thao tác trong thư mục được server cấp và truyền file lên/xuống bằng giao diện đồ họa.

Nội dung đề có nhắc tham khảo TFTP. TFTP chuẩn là giao thức truyền file đơn giản, không có chức năng xác thực người dùng và quản lý thư mục theo tài khoản như yêu cầu này. NetVault lựa chọn giao thức riêng trên TCP/TLS để thực hiện đầy đủ các chức năng, không tuyên bố tương thích TFTP. Tham khảo: [RFC 1350, phần Purpose](https://www.rfc-editor.org/rfc/rfc1350).

## Kiến trúc

```mermaid
flowchart LR
    U[Người dùng] --> G[GUI Python / Tkinter]
    G --> P[VaultClient / NVP1]
    P <-->|TCP + TLS| S[Server C / OpenSSL]
    S --> A[Đăng ký và đăng nhập]
    A --> D[(SQLite: tài khoản và hash)]
    S --> F[Kiểm tra phiên và đường dẫn]
    F --> H[Thư mục riêng users/id]
    F --> T[Vùng upload tạm]
```

Server C chịu trách nhiệm toàn bộ xác thực, phân quyền, quản lý thư mục và dữ liệu. Client không tự quyết định quyền, không mở trực tiếp `data/`. GUI dùng worker thread để thực hiện I/O; kết quả và tiến độ chuyển về Tk main thread qua queue, giúp cửa sổ tiếp tục phản hồi khi truyền file.

Server dùng một pthread cho mỗi kết nối. Tối đa 64 client; mỗi kết nối có root directory descriptor và trạng thái upload riêng. Mutex xác thực bảo vệ các thao tác SQLite/transaction; mutex filesystem bảo vệ thao tác đổi namespace và công bố file. Không giữ mutex filesystem trong toàn bộ lượt truyền mạng, vì vậy một upload chậm không khóa tất cả người dùng.

Kết nối SQLite mở bằng `SQLITE_OPEN_FULLMUTEX`; dự án còn dùng mutex quanh transaction nhiều câu lệnh để tránh xen kẽ nghiệp vụ. Xem [SQLite threading modes](https://www.sqlite.org/threadsafe.html).

## Dữ liệu tài khoản

```sql
CREATE TABLE users (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    username TEXT NOT NULL UNIQUE,
    salt BLOB NOT NULL,
    password_hash BLOB NOT NULL,
    created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
```

Đăng ký tạo salt 16 byte bằng OpenSSL RAND_bytes, dẫn xuất hash 32 byte bằng PBKDF2-HMAC-SHA256 với 200000 vòng. Mật khẩu không lưu dạng rõ. Đăng nhập dẫn xuất lại và so sánh hash bằng CRYPTO_memcmp. Cách gọi được triển khai qua [PKCS5_PBKDF2_HMAC của OpenSSL](https://docs.openssl.org/3.0/man3/PKCS5_PBKDF2_HMAC/).

Đăng ký dùng transaction: thêm tài khoản, tạo thư mục số ID, rồi COMMIT. Nếu lỗi tạo thư mục thì ROLLBACK. Thư mục trống bị sót trước COMMIT có thể được thu hồi khi cấp ID đó lại; không xóa một thư mục có nội dung. Hai đăng ký cùng tên được ràng buộc UNIQUE ngăn trùng.

```text
data/
  server.lock
  accounts.sqlite3
  users/
    1/                   thư mục tài khoản id=1
      BaoCao/
    2/                   thư mục tài khoản id=2
  transfers/
    upload-<random>      chỉ tồn tại khi upload đang diễn ra
```

Server giữ khóa độc quyền trên thư mục dữ liệu để hai tiến trình không cùng dùng vùng tạm hoặc dọn upload của nhau. Dừng server trước khi sao lưu; SQLite có thể tạo thêm WAL/SHM khi đang hoạt động.

## Phân quyền đường dẫn

Gốc `/` mà client nhìn thấy là `users/<id>/` của phiên, không phải gốc hệ điều hành. Client không truyền ID để chọn thư mục tài khoản.

Server xử lý theo các bước:

1. Kiểm tra chuỗi UTF-8, giới hạn độ dài, ký tự không được hỗ trợ.
2. Chuẩn hóa các thành phần `.`, `..`, dấu `/`; từ chối `..` vượt gốc.
3. Dùng descriptor thư mục gốc của tài khoản, mở từng thư mục con bằng `openat` + `O_DIRECTORY` + `O_NOFOLLOW`.
4. File cuối cũng mở bằng `O_NOFOLLOW`; chỉ chấp nhận file thường hoặc thư mục trong các thao tác phù hợp.
5. Khi upload COMMIT, phân giải lại đích và kiểm tra quy tắc ghi đè dưới mutex trước `renameat`.

Cách này không dựa vào việc nối chuỗi rồi kiểm tra tiền tố của đường dẫn. API thư mục tương đối và hành vi `O_NOFOLLOW` được mô tả trong [Linux open/openat](https://man7.org/linux/man-pages/man2/openat.2.html).

Mô hình bảo vệ là chống truy cập trái phép từ client mạng. Người quản trị có quyền đọc thư mục dữ liệu trên chính máy server vẫn phải được tin cậy; đây không phải cơ chế mã hóa file khi lưu trên đĩa.

## Truyền file và toàn vẹn

TCP/TLS cung cấp kênh có thứ tự; ứng dụng vẫn cần header độ dài vì socket không giữ ranh giới thông điệp. Lớp protocol có vòng lặp đọc/ghi đủ và giới hạn frame.

Upload ghi vùng tạm và có SHA-256 khai báo trước; server tự tính lại khi nhận. File chỉ được công bố sau khi nhận đủ, hash khớp, đồng bộ file và kiểm tra đích lại. Một upload bị ngắt/hủy giữ nguyên file đích cũ. Hai upload không cho ghi đè cùng đích chỉ có một COMMIT thành công.

Download tính SHA-256 khi server đọc và gửi ở frame END. Client tự tính khi ghi file tạm, kiểm tra kích thước/hash rồi mới công bố. Ghi đè local chỉ xảy ra khi người dùng đã xác nhận. `renameat` dùng để thay thế file upload trong cùng filesystem; xem [Linux rename](https://man7.org/linux/man-pages/man2/renameat2.2.html).

TLS được thực hiện bằng OpenSSL ở server và module `ssl` của Python ở client. Client nạp chứng chỉ công khai được server cung cấp và xác minh hostname/IP; xem [Python SSLContext](https://docs.python.org/3/library/ssl.html).

## Giao diện

![Đăng nhập](images/login.png)

![Quản lý file](images/files.png)

Giao diện có đăng ký/đăng nhập, cây danh sách một cấp, đường dẫn, lên thư mục cha, tiến độ và hủy truyền. Đổi tên có thể dùng đường dẫn đích để di chuyển trong tài khoản. Xóa thư mục chỉ áp dụng với thư mục rỗng, giúp tránh xóa nhầm một cây dữ liệu.

## Kiểm thử và hướng phát triển

Đã kiểm tra chức năng, dữ liệu nhị phân, giao thức bị chia/gộp, nhiều client, cạnh tranh COMMIT, sai hash, mất kết nối, symlink, path traversal, lưu dữ liệu và khởi động lại. Kiểm thử GUI chạy các callback với I/O thật; hộp thoại được cung cấp đầu vào tự động. Kết quả chi tiết nằm trong [KET_QUA_KIEM_THU.md](KET_QUA_KIEM_THU.md).

Các phần mở rộng hợp lý: quota tổng theo tài khoản, đổi/quên mật khẩu, giới hạn đăng nhập theo IP, phân trang danh sách lớn, tiếp tục truyền file bị ngắt và quản trị tài khoản. Chưa triển khai các phần này trong phiên bản hiện tại. Không có số liệu tải lớn hoặc cam kết dùng cho hệ thống sản xuất.
