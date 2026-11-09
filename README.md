# Báo cáo Đồ án 2 – Memory

Nhánh `latex` chỉ chứa báo cáo. Code nằm ở nhánh `pgtbl`.

## Phân công

Mỗi thành viên chọn một vai A, B hoặc C, rồi ghi tên mình vào `sections/01-phancong.tex`.

| Vai | Code | Tệp báo cáo (`sections/`) |
|---|---|---|
| A | Bài 3: `PTE_A`, system call `pgaccess`, chương trình test `pgaccess` | `51-pgaccess`, `52-pte-a`, `83-kiemthu-pgaccess` |
| B | Bài 1: `freemem` trong `sysinfo`, thêm test vào `sysinfotest`. Gộp code, đóng gói bài nộp | `01-phancong`, `02-hoanthanh`, `3-freemem`, `6-files`, `81-kiemthu-sysinfo` |
| C | Bài 2: `vmprint()`, cơ chế để người dùng chọn in page table khi `exec`, giải thích các trang lá | `41-vmprint`, `42-exec-print`, `43-leaf-pages`, `82-kiemthu-vmprint` |

Cả ba người đều viết mục 7, 9 và 10, mỗi người một tệp: `7-thietke-X`, `9-khokhan-X`, `10-chuahieu-X`, với X là A, B hoặc C. Các tệp này chỉ chứa các dòng `\item ...`.

Điểm theo đề: bài 1 được 2 điểm, bài 2 và bài 3 mỗi bài 4 điểm.

## Viết báo cáo

- Chỉ sửa tệp của mình. Không cần sửa `report.tex` hay `main.tex`.
- Tệp chỉ chứa nội dung, không viết lại tiêu đề mục vì khung đã có. Muốn chia nhỏ thì dùng `\subsubsection`.
- Tệp chưa có thì báo cáo vẫn compile được, chỗ đó hiện dòng chữ đỏ ghi tên tệp còn thiếu.
- Hình để trong `images/` và đặt tiền tố theo mục, ví dụ `images/43-vmprint-output.png`.
- Theo đề, báo cáo phải ngắn gọn và không dán source code.

Commit vào nhánh `latex`. Nên `git pull --rebase` trước khi push.

Compile bằng Docker:

```
cd 24120048_24120090_24120405_Report
docker run --rm -u $(id -u):$(id -g) -e HOME=/tmp -v "$PWD":/doc -w /doc \
  texlive/texlive:latest latexmk -pdf -shell-escape main.tex
```

`main.pdf` không được commit, ai cần xem thì tự compile.

## Lưu ý khi viết code (nhánh `pgtbl`)

- Mỗi người làm trên một nhánh riêng tách từ `pgtbl`, ví dụ `freemem`, `vmprint`, `pgaccess`. B gộp các nhánh vào `pgtbl`.
- Số syscall: `syscall.h` của nhánh `pgtbl` đã dùng tới số 34 (`SYS_kpgtbl`). Để tránh trùng số, A dùng **35** cho `SYS_pgaccess`. Nếu cơ chế in page table của C cần thêm syscall thì dùng **36**.
- `user/pgtbltest.c` của nhánh `pgtbl` (bản MIT 2024) không có `pgaccess_test`, nên phải tự viết chương trình test `pgaccess`.
