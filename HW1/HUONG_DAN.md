# Bài tập tuần 1 – IT4062

**Sinh viên:** Lê Quang Lợi  
**MSSV:** 20235767

## 1. Các file

- `main.c`: mã nguồn C, đã điền MSSV để ghi `log_20235767.txt`.
- `Makefile`: biên dịch chương trình bằng GCC.
- `account.txt`: dữ liệu tài khoản theo ví dụ của đề.
- `test_input.txt`: chuỗi thao tác kiểm thử.
- `ket_qua_chay.txt`: đầu ra thực tế đã chạy bằng chương trình biên dịch trên máy.
- `log_20235767.txt`: nhật ký thực tế tương ứng với lần chạy mẫu.
- `account_manager.exe`: chương trình đã biên dịch cho Windows, có thể chạy ngay.
- `CHAY_THU.cmd`: mở chương trình ở chế độ nhập tương tác trên Windows.

## 2. Ý tưởng và giải thích mã nguồn

Chương trình dùng chuỗi `current_user` lưu tên tài khoản đang đăng nhập. Chuỗi rỗng nghĩa là chưa đăng nhập. Không có mật khẩu vì đề chỉ yêu cầu username.

1. **Log in:** nhập username; nếu đã có phiên đăng nhập thì từ chối. Nếu chưa đăng nhập, đọc `account.txt`: không tìm thấy thì báo không tồn tại, status bằng 0 thì báo bị khóa, status bằng 1 thì lưu username và báo thành công.
2. **Post message:** luôn cho nhập cả dòng thông điệp trước khi kiểm tra đăng nhập, đúng thứ tự đề yêu cầu. Có phiên đăng nhập thì báo thành công, nếu chưa có thì báo thất bại. Đề không yêu cầu lưu bài đăng riêng; nội dung được ghi vào nhật ký.
3. **Logout:** nếu đang đăng nhập thì xóa `current_user`; nếu chưa đăng nhập thì báo lỗi.
4. **Exit:** ghi nhật ký thành công và kết thúc chương trình.

Mỗi lựa chọn hợp lệ được ghi một dòng log dạng:

```text
[dd/mm/yyyy hh:mm:ss] $ Chức năng $ Giá trị nhập $ +OK hoặc -ERR
```

Thời gian được lấy khi nhận lựa chọn. Đăng xuất và thoát có giá trị nhập rỗng. File log mở ở chế độ nối thêm nên các lần chạy trước được giữ lại. Menu nhập sai được yêu cầu nhập lại. Nếu không thể mở hoặc ghi log, chương trình báo lỗi; nếu file tài khoản không đọc được hoặc sai định dạng, đăng nhập thất bại.

Các hàm được tách theo nhiệm vụ: `read_line`, `data_path`, `account_status`, `write_log`, `log_in`, `main`. Bộ đệm nhập giới hạn 4095 ký tự; dòng vượt giới hạn bị từ chối và phần dư được đọc bỏ để không ảnh hưởng thao tác tiếp theo.

## 3. Chạy trên Windows

Giải nén toàn bộ ZIP, mở `CHAY_THU.cmd` rồi thao tác theo menu. Giữ `account.txt` cạnh `account_manager.exe`. Không chạy trực tiếp bên trong cửa sổ xem ZIP.

Nếu có GCC và Make trong PATH, mở terminal tại thư mục bài và chạy:

```text
mingw32-make
.\account_manager.exe
```

Tên lệnh Make trên một số máy là `make`. Trên máy đã dùng kiểm thử, GCC 3.4.2 bị lỗi ở công cụ `collect2`, nên bản EXE đi kèm được biên dịch bằng GCC rồi liên kết trực tiếp bằng GNU ld. Mã nguồn biên dịch với `-std=c99 -Wall -Wextra -pedantic -O2` không có cảnh báo. Lệnh Make thông thường cần bộ GCC hoạt động đầy đủ.

## 4. Chạy trên Linux hoặc môi trường GCC

Mở terminal tại thư mục bài:

```sh
make
./account_manager
```

Hoặc không dùng Make:

```sh
gcc -std=c99 -Wall -Wextra -pedantic -O2 main.c -o account_manager
./account_manager
```

Chạy kịch bản mẫu tự động:

```sh
./account_manager < test_input.txt
```

Chạy từ thư mục bài bằng đường dẫn `./account_manager` hoặc đường dẫn đầy đủ để chương trình tìm đúng file dữ liệu cạnh file thực thi. Không gọi chỉ bằng tên qua PATH từ thư mục khác.

## 5. Nếu dùng OnlineGDB

Chọn ngôn ngữ C, đưa nội dung `main.c` vào mã nguồn và thêm file `account.txt` với nội dung dưới đây vào cùng dự án:

```text
tungbt 1
levn 0
hungbt 1
```

Chạy chương trình rồi nhập lần lượt các lựa chọn trong bảng bên dưới. Nếu môi trường dùng đầu vào dạng văn bản, dán toàn bộ nội dung `test_input.txt` làm đầu vào. OnlineGDB có thể biên dịch trực tiếp file C; vẫn giữ Makefile trong ZIP theo yêu cầu PDF.

## 6. Các tình huống cần chụp màn hình

| Lựa chọn | Nội dung nhập | Kết quả mong đợi |
|---|---|---|
| 1 | tung | Account is not exist |
| 1 | levn | Account is banned |
| 2 | How are you? | You have not logged in. |
| 3 | Không nhập thêm | You have not logged in. |
| 1 | tungbt | Hello tungbt |
| 1 | hungbt | You have already logged in |
| 2 | How are you | Successful post |
| 3 | Không nhập thêm | Successful log out |
| 2 | Bye bye | You have not logged in. |
| 3 | Không nhập thêm | You have not logged in. |
| 4 | Không nhập thêm | Goodbye! |

Gợi ý chụp 3 ảnh khi chạy tương tác bằng `CHAY_THU.cmd` hoặc môi trường C bạn chọn:

1. Các trường hợp thất bại ở 4 dòng đầu bảng.
2. Đăng nhập thành công, đăng nhập trùng, đăng bài và đăng xuất thành công.
3. Mở `log_20235767.txt` sau khi chạy để thấy thời gian, chức năng, giá trị nhập và mã kết quả.

Trên Windows dùng **Win + Shift + S** để chụp vùng cửa sổ. Ảnh nên có cả mã nguồn hoặc tên chương trình và kết quả đọc được. Các file TXT đi kèm là kết quả chạy, **không phải ảnh chụp màn hình**; bạn cần chụp ảnh phiên chạy của mình theo yêu cầu cô.

## 7. Kiểm tra đã thực hiện

Đã chạy 9 kịch bản: chuỗi 11 thao tác trong bảng và kiểm tra từng dòng log; thiếu account.txt; status sai; dòng tài khoản dư trường; dòng tài khoản quá dài; không mở được file log; menu sai và đăng nhập lại sau đăng xuất; đầu vào quá dài và thông điệp chứa `$`; kết thúc đầu vào không có newline. Các kịch bản đều đạt.

File nộp đã đặt tên `LeQuangLoi_20235767_HW1.zip`. Cô thông báo nơi nộp sau; chưa có thao tác nộp bài nào được thực hiện.
