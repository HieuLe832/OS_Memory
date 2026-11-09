# Hướng dẫn chung (cả nhóm đọc trước)

Thứ tự đọc: file này trước, sau đó tới file của vai mình (`A-pgaccess.md`, `B-freemem.md` hoặc `C-vmprint.md`). Cuối cùng đọc lướt hai file còn lại, vì lúc vấn đáp thầy có thể hỏi bất kỳ ai về bất kỳ bài nào.

Code trong các file hướng dẫn đã được chạy thật trên nhánh `pgtbl`, kết quả:

- `sysinfotest`: 131/131 PASS (118 test của Lab1 cộng 13 test `freemem`)
- `pgaccesstest`: 26/26 PASS
- `usertests -q`: ALL TESTS PASSED

## 1. Môi trường

**Cách 1: cài thẳng trên Ubuntu/Debian**

```
sudo apt install git build-essential gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu qemu-system-misc
```

**Cách 2: dùng Docker, không cần cài gì vào máy.** Tạo file `Dockerfile`:

```
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends make gcc gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu qemu-system-misc python3 libc6-dev && rm -rf /var/lib/apt/lists/*
```

Build image một lần:

```
docker build -t xv6-build .
```

Sau đó, đứng trong thư mục xv6 chạy:

```
docker run --rm -it -u $(id -u):$(id -g) -v "$PWD":/xv6 -w /xv6 xv6-build make TOOLPREFIX=riscv64-linux-gnu- qemu
```

Thoát QEMU bằng `Ctrl-a` rồi bấm `x`.

## 2. Lấy code

```
git clone https://github.com/HieuLe832/OS_Memory
cd OS_Memory
git switch pgtbl
make qemu
```

Trong xv6 chạy `sysinfotest`, kết quả phải là `118 passed, 0 failed`. Nhánh `pgtbl` đã có sẵn code `sysinfo` của Lab1.

## 3. Quy trình git

- Mỗi vai làm trên một nhánh riêng tách từ `pgtbl`:
  ```
  git switch -c pgaccess pgtbl    # A
  git switch -c freemem pgtbl     # B
  git switch -c vmprint pgtbl     # C
  ```
- Push nhánh của mình lên rồi báo B. B gộp cả ba nhánh vào `pgtbl`.
- A và C cùng sửa `kernel/syscall.h`, `kernel/syscall.c`, `user/user.h`, `user/usys.pl` và `Makefile`, nên khi gộp sẽ có conflict. Các conflict này đều chỉ là hai bên cùng thêm dòng mới, giải quyết bằng cách **giữ cả hai**.
- Số syscall đã chia sẵn để tránh trùng: `SYS_pgaccess` là **35** (A), `SYS_pgprint` là **36** (C).
- Viết code theo style của xv6: thụt 2 khoảng trắng, viết `if(` liền không cách, tên hàm đặt ở đầu dòng.

## 4. Kiến thức nền: page table Sv39

Phần này cả ba bài đều dùng. Nên đọc thêm chương 3 sách xv6, cùng các file `kernel/memlayout.h`, `kernel/vm.c` và `kernel/kalloc.c`.

**Địa chỉ ảo 39 bit** được tách thành ba chỉ số 9 bit và một offset 12 bit:

```
 38      30 29      21 20      12 11         0
+----------+----------+----------+------------+
| L2 index | L1 index | L0 index |   offset   |
+----------+----------+----------+------------+
```

Mỗi trang page table chiếm 4096 byte, gồm 512 PTE, mỗi PTE 8 byte. Phần cứng đi theo ba cấp: dùng L2 index để chọn PTE trong trang gốc (địa chỉ gốc nằm trong `satp`), PTE đó trỏ tới trang cấp 1, rồi tiếp tục như vậy xuống cấp 0. PTE ở cấp 0 trỏ tới trang dữ liệu thật. Trong code, macro `PX(level, va)` lấy chỉ số của từng cấp.

**Cấu trúc một PTE (64 bit):**

| Bit | Tên | Ý nghĩa |
|---|---|---|
| 0 | V | PTE hợp lệ |
| 1 | R | được đọc |
| 2 | W | được ghi |
| 3 | X | được thực thi |
| 4 | U | user mode được truy cập (không có U thì chỉ kernel dùng được) |
| 5 | G | global (xv6 không dùng) |
| 6 | **A** | accessed: trang đã được đọc, ghi hoặc fetch lệnh từ lần xóa trước |
| 7 | D | dirty: trang đã bị ghi |
| 8–9 | RSW | dành cho phần mềm |
| 10–53 | PPN | số trang vật lý. `PTE2PA(pte)` = `(pte >> 10) << 12` |

- PTE có R = W = X = 0 là **non-leaf**: nó trỏ tới trang page table cấp dưới. Ngược lại là **leaf**: nó trỏ tới trang dữ liệu.
- Các macro hay dùng nằm ở cuối `kernel/riscv.h`: `PTE2PA`, `PA2PTE`, `PTE_FLAGS`, `PX`, `PGROUNDUP`, `PGROUNDDOWN`, `MAXVA`.
- `walk(pagetable, va, alloc)` trong `kernel/vm.c` trả về con trỏ tới PTE cấp 0 của `va`. Nếu `va >= MAXVA` thì nó **panic**.
- Kernel đọc và ghi bộ nhớ của user (`copyout`, `copyin`, `loadseg`) qua **địa chỉ vật lý**, dùng page table của kernel (ánh xạ thẳng KERNBASE..PHYSTOP), chứ không đi qua page table của user. Điều này ảnh hưởng tới bit A ở bài 3 và bài 2.

**Không gian địa chỉ của một process user** (xem `exec.c` và `memlayout.h`):

```
MAXVA ─┬──────────────┐
       │  TRAMPOLINE  │  R X, không U (code chuyển user <-> kernel, dùng chung với kernel)
       │  TRAPFRAME   │  R W, không U (nơi lưu thanh ghi user khi trap)
       │      ...     │
       │  heap (sbrk) │  R W U
       │  user stack  │  R W U (1 trang)
       │  guard page  │  R W, không U (bắt lỗi tràn stack)
       │  data / bss  │  R W U
   0  ─┴  text        ┘  R X U
```

## 5. Các lệnh test

| Lệnh trong xv6 | Kiểm tra gì |
|---|---|
| `sysinfotest` | Toàn bộ test của Lab1 và test `freemem` (test 18) |
| `sysinfotest 18` | Chỉ chạy test `freemem` |
| `pgaccesstest` | 13 kịch bản `pgaccess` |
| `pgprint echo hi` | In page table của `echo` rồi in `hi` |
| `echo hi` | Phải **không** in page table |
| `usertests -q` | Kiểm tra không làm hỏng chỗ nào khác của xv6 (chạy vài phút) |

## 6. Ôn vấn đáp

Theo đề, phần vấn đáp chấm mức độ hiểu code của từng người.

- Tự gõ lại code theo hướng dẫn thay vì copy patch. Gõ tới đâu, đọc phần "vì sao" tới đó.
- Làm các bài "Thử phá để hiểu" trong file của mình: sửa một dòng, xem test nào fail và vì sao. Đây là cách nhanh nhất để trả lời được câu "nếu bỏ dòng này thì sao?".
- Tự trả lời các câu trong mục "Câu hỏi vấn đáp" trước, rồi mới mở phần đáp án ra xem.
- Phải trả lời được ít nhất các câu cơ bản của cả hai bài còn lại.

## 7. Lời giải tham khảo

File [`code/loi-giai-lab2.patch`](code/loi-giai-lab2.patch) là lời giải đầy đủ của cả ba bài, đã chạy pass hết. Nên tự làm trước rồi dùng file này để đối chiếu.

File patch nằm ở nhánh `latex`. Đang ở nhánh code thì lấy nó ra như sau (nếu bạn clone từ GitHub thì remote tên là `origin`):

```
git fetch origin
git show origin/latex:huong-dan/code/loi-giai-lab2.patch > ../loi-giai.patch
```

Sau đó, trên nhánh tách từ `pgtbl`:

```
git apply --check ../loi-giai.patch                              # chỉ kiểm tra, không sửa gì
git apply --include='user/pgaccesstest.c' ../loi-giai.patch      # chỉ lấy một file
git apply ../loi-giai.patch                                      # áp toàn bộ lời giải
```
