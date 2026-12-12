# Archive verification — 2026-11-04

Source: `D:\Net dev`; all six assignment source trees, Makefiles, launch scripts,
guides, verification harnesses and historical result files are retained.
The seven Python verification harnesses pass Python syntax compilation.

No C compiler is available in PATH or in the project. No C build or network
functional test was rerun for this archive; previous result files remain historical
evidence only. Build first on a machine with GCC/Make as described in README.
HW6/Bai2 requires Linux for the actual fork() implementation. Existing verification
scripts are Windows-specific except the WSL harness, whose distro/mount path must
be adapted to the local machine. Browser profiles, tool installations, binary
outputs and repeated submission ZIP files are excluded.

Follow-up WSL check on 2026-11-04: read-only execution outside the sandbox
successfully listed the existing `docker-desktop` distro. The shell started in
`/mnt/host/d/Mobile/project-archive/staging/network-programming-homework`.
`command -v gcc`, `command -v make` and `command -v clang` returned no paths,
so that existing distro cannot provide the needed compiler/build tools.
No WSL distribution, compiler, package or global configuration was installed or
changed. The initial sandbox E_ACCESSDENIED was an access limitation, not evidence
that WSL was absent.

Generated uploads and Caesar output are preserved separately in a local private
backup, outside this Git tree. account.txt files contain documented synthetic
assignment accounts, not production credentials.

## 2026-12-02: HW8

HW8 Bài 1 (nonblocking TCP, writev/readv) và Bài 2 (UDP O_ASYNC/SIGIO DNS) đã được bổ sung, cùng Makefile, hướng dẫn, launchers WSL, dữ liệu mẫu, ảnh chụp demo thật và verify_hw8.py. Mỗi bản cá nhân đạt 10 nhóm kiểm tra mỗi bài. Binary Linux x86_64 được biên dịch tĩnh bằng TCC/musl trong môi trường tạm; Makefile dùng GCC. Log ghi rõ fixture hosts tạm và DNS trực tiếp. ZIP riêng được tạo cho Lê Quang Lợi 20235767 và Đỗ Đức Tuân 20235859. Các bộ công cụ tạm được dọn sau khi hoàn tất; không cài gói vào distro Docker Desktop.

Bổ sung bản riêng HW8 cho Nguyễn Tuấn Thành 20235833: đổi thông tin cá nhân và dữ liệu mẫu, biên dịch lại 4 binary Linux, chạy đạt 10 nhóm kiểm thử cho mỗi bài (20 nhóm tổng cộng). ZIP NguyenTuanThanh_20235833_HW8.zip chứa cả hai bài, không chứa ảnh; hai ảnh demo thực tế được giữ riêng trong D:\Netdev\NguyenTuanThanh_20235833_HW8\HW8 để gửi riêng.

Đã tách ZIP HW8 theo từng bài cho cả ba người: LeQuangLoi_20235767, DoDucTuan_20235859 và NguyenTuanThanh_20235833. Dùng các file *_HW8_Bai1.zip để nộp Bài 1; *_HW8_Bai2.zip được lưu riêng. Mỗi ZIP chỉ chứa mã nguồn, binary, hướng dẫn, Makefile và script kiểm thử của đúng bài đó, không kèm ảnh. Mã C và binary giữ nguyên; CRC/nội dung cả sáu ZIP đã được kiểm tra, demo chạy thực tế từ cả sáu bản giải nén đều đạt. Log 10 nhóm kiểm thử trong mỗi ZIP là log thực tế trước khi tách, được ghi rõ trong hướng dẫn. Các ZIP gộp cũ và ảnh riêng được giữ nguyên.
