# Báo cáo Đồ án 2 – Memory

Nhánh `latex` chứa báo cáo và hướng dẫn làm bài. Code nằm ở nhánh `pgtbl`.

## Hướng dẫn làm bài (khuyến khích làm theo)

Thư mục [`huong-dan/`](huong-dan/) hướng dẫn từng bước cho từng vai: code, cách test, nội dung cần viết vào báo cáo, và câu hỏi ôn vấn đáp kèm đáp án. Code trong hướng dẫn đã được chạy thử và pass hết các test.

1. [`00-chung.md`](huong-dan/00-chung.md): cả nhóm đọc trước (môi trường, git, kiến thức nền về page table, các lệnh test)
2. [`A-pgaccess.md`](huong-dan/A-pgaccess.md): vai A, bài 3
3. [`B-freemem.md`](huong-dan/B-freemem.md): vai B, bài 1, gộp code và nộp bài
4. [`C-vmprint.md`](huong-dan/C-vmprint.md): vai C, bài 2
5. [`code/loi-giai-lab2.patch`](huong-dan/code/loi-giai-lab2.patch): lời giải đầy đủ để đối chiếu sau khi tự làm

Vấn đáp chấm mức độ hiểu bài của từng người, nên ngoài bài của mình, mỗi người cũng phải trả lời được các câu cơ bản của hai bài còn lại.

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
