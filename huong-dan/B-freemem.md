# Vai B: Bài 1, `freemem` trong `sysinfo` (2 điểm), gộp code và nộp bài

## Đề yêu cầu gì

Bổ sung vào system call `sysinfo` của Lab1 **số byte bộ nhớ vật lý còn trống**.

`struct sysinfo` của nhóm là bản riêng (có `nfile`, `files[]`, `nproc`, `procs[]`), nên chỉ cần thêm một trường `freemem`.

## Đọc trước

- `kernel/kalloc.c`: toàn bộ file, khoảng 80 dòng.
- `sys_sysinfo()` trong `kernel/sysproc.c`. Đây là code Lab1: chép từng phần của struct ra user bằng `copyout` theo `offsetof`.
- Chương 3.5 sách xv6 (Code: Physical memory allocator).

**Bộ cấp phát trang của xv6** quản lý bộ nhớ trống bằng một danh sách liên kết `kmem.freelist`. Mỗi trang trống chứa luôn `struct run { struct run *next; }` ở đầu trang, nên danh sách không tốn thêm bộ nhớ nào. `kalloc()` lấy trang đầu danh sách ra, `kfree()` đẩy trang vào đầu danh sách. Danh sách được bảo vệ bằng `kmem.lock`.

## Các bước

### Bước 1: đếm bộ nhớ trống (`kernel/kalloc.c`)

Thêm vào cuối file:

```c
// Return the number of bytes of free physical memory:
// one PGSIZE for every page on the free list.
uint64
kfreemem(void)
{
  struct run *r;
  uint64 n = 0;

  acquire(&kmem.lock);
  for(r = kmem.freelist; r; r = r->next)
    n += PGSIZE;
  release(&kmem.lock);

  return n;
}
```

Khai báo trong `kernel/defs.h`, ở phần `// kalloc.c`:

```c
uint64          kfreemem(void);
```

### Bước 2: thêm trường vào struct (`kernel/sysinfo.h`)

```c
struct sysinfo {
  uint64 freemem;   // bytes of free physical memory
  int nfile;
  ...
```

### Bước 3: chép ra user (`kernel/sysproc.c`, trong `sys_sysinfo`)

Thêm vào ngay trước `return 0;`:

```c
  uint64 freemem = kfreemem();
  if(copyout(p->pagetable, addr + __builtin_offsetof(struct sysinfo, freemem), (char *)&freemem, sizeof(freemem)) < 0)
    return -1;
```

### Bước 4: test (`user/sysinfotest.c`)

Thêm hàm `test_freemem()` vào ngay trước `struct test {...} tests[]`, rồi thêm một dòng vào cuối mảng `tests[]`:

```c
  { test_freemem,    "freemem: sbrk, fork, out of memory" },
```

Code đầy đủ của `test_freemem()` và hàm phụ `usedpages()` có trong patch lời giải (phần `user/sysinfotest.c`). Các kịch bản:

| Kiểm tra | Mong đợi | Ý nghĩa |
|---|---|---|
| `freemem` > 0, chia hết cho PGSIZE, ≤ 128MB | đúng | Đếm theo trang; RAM của QEMU là 128MB |
| `sbrk(PGSIZE)` rồi `sbrk(-PGSIZE)` | dùng 1 trang, rồi trả về 0 | Đúng khi heap không vượt qua ranh giới 2MB. Nếu vượt qua thì phải cấp thêm một trang page table cấp 0, xem câu hỏi 8 |
| `sbrk(10*PGSIZE)` rồi trả lại | 10, rồi 0 | |
| Gọi `sysinfo` hai lần liên tiếp | 0 | Bản thân `sysinfo` không cấp phát gì |
| `fork` | dùng ≥ số trang của cha + 1 | Con được chép mọi trang, cộng trapframe và các trang page table |
| Process con thoát | trở về 0 | Bộ nhớ của con được trả lại hết |
| Process con `sbrk` tới khi lỗi | `freemem` bằng 0 (hoặc 1 trang) | Hết bộ nhớ thì `freemem` phải về 0 |

Chạy `sysinfotest 18` phải ra `13 passed`. Chạy `sysinfotest` (cả 18 test) phải ra `131 passed, 0 failed`.

Kết quả thật khi chạy:

```
  freemem = 133156864 bytes (32509 pages)
  fork used 33 pages for a parent of 27 pages
```

## Thử phá để hiểu

1. Đổi `n += PGSIZE` thành `n++`: các kiểm tra trong test 18 fail, vì `freemem` giờ đếm số trang chứ không phải số byte.
2. Bỏ `acquire`/`release`: test vẫn pass. Hãy giải thích vì sao vẫn sai (xem câu hỏi 2).
3. Trong test, thử `sbrk` sao cho heap vượt qua mốc 2MB (ví dụ `sbrk(600 * PGSIZE)`): số trang dùng sẽ nhiều hơn số trang xin thêm 1. Giải thích vì sao.

## Viết báo cáo

- `3-freemem.tex`: cách tính (duyệt free list nhân với PGSIZE, có giữ lock), trường mới trong struct, cách chép ra user. Thêm một hai câu về lựa chọn khác: giữ một biến đếm, tăng giảm trong `kalloc`/`kfree`, để lấy kết quả trong O(1).
- `01-phancong.tex`: điền MSSV, họ tên, mức độ đóng góp.
- `02-hoanthanh.tex`: bảng các yêu cầu của đề và trạng thái, giống Lab1.
- `6-files.tex`: danh sách các file đã sửa, mỗi file một dòng mô tả. Lấy bằng `git diff --stat db30f8d`.
- `81-kiemthu-sysinfo.tex`: bảng kịch bản như trên cùng output thật.

## Gộp code và nộp bài

1. Gộp nhánh của ba người vào `pgtbl`:
   ```
   git switch pgtbl
   git merge freemem
   git merge pgaccess
   git merge vmprint
   ```
   Conflict ở `syscall.h`, `syscall.c`, `user.h`, `usys.pl`, `Makefile` là hai bên cùng thêm dòng: giữ cả hai.
2. `make clean && make qemu`, rồi chạy hết bảng test trong mục 5 của `00-chung.md`, kể cả `usertests -q`.
3. Tạo file patch. Mốc so sánh là commit gốc của MIT `db30f8d` ("update to print_kpgtbl"), nên patch gồm cả phần Lab1 đã chuyển sang lẫn Lab2:
   ```
   git diff db30f8d > 24120048_24120090_24120405.patch
   ```
4. Tạo file zip source sạch (không có file build, không có `.git`):
   ```
   git archive --format=zip --prefix=xv6-labs-2024/ -o xv6-labs-2024.zip pgtbl
   ```
5. Compile báo cáo ra `24120048_24120090_24120405_Report.pdf`.
6. Cho cả ba file vào thư mục `24120048_24120090_24120405/` rồi nén thành `24120048_24120090_24120405.zip`, giống bài nộp Lab1.

## Câu hỏi vấn đáp

<details><summary>1. Free list lưu ở đâu? Có tốn bộ nhớ không?</summary>

Mỗi trang trống chứa luôn `struct run` (con trỏ `next`) ở đầu trang. Danh sách nằm ngay trong chính các trang trống nên không tốn thêm bộ nhớ.
</details>

<details><summary>2. Vì sao phải giữ <code>kmem.lock</code> khi đếm?</summary>

xv6 chạy nhiều CPU. Trong lúc đang duyệt, CPU khác có thể `kalloc` đúng trang mình đang đứng và ghi rác vào nó (`memset(..., 5, ...)`). Khi đó `r->next` thành `0x0505...`, kernel sẽ đi theo con trỏ rác và bị page fault, hoặc đếm sai. Bỏ lock thì test vẫn thường pass, vì tranh chấp hiếm khi xảy ra, nhưng code vẫn sai.
</details>

<details><summary>3. Vì sao lúc khởi động <code>freemem</code> khoảng 127MB chứ không phải 128MB?</summary>

RAM chạy từ `KERNBASE` tới `PHYSTOP`, tức 128MB. Phần đầu bị code và data của kernel chiếm (tới ký hiệu `end`, `kinit` chỉ đưa vào free list phần từ `end` tới `PHYSTOP`). Thêm nữa, một số trang đã được cấp: page table của kernel, kernel stack của 64 process, và bộ nhớ của `init`, `sh` cùng chính `sysinfotest`.
</details>

<details><summary>4. Vì sao <code>fork</code> dùng 33 trang khi process cha có 27 trang?</summary>

Gồm 27 trang dữ liệu được `uvmcopy` chép sang, 1 trang trapframe, và 5 trang page table: trang gốc, cộng 2 trang (cấp 1 và cấp 0) cho vùng địa chỉ thấp, cộng 2 trang cho vùng trampoline/trapframe ở đỉnh. Tổng là 27 + 1 + 5 = 33. Kernel stack không tính vào, vì đã được cấp sẵn từ lúc khởi động (`proc_mapstacks`).
</details>

<details><summary>5. <code>sbrk(-n)</code> có trả lại trang page table không?</summary>

Không. `uvmdealloc` gọi `uvmunmap` để giải phóng các trang dữ liệu, còn các trang page table vẫn giữ lại. Chúng chỉ được giải phóng khi process thoát (`freewalk`).
</details>

<details><summary>6. Vì sao khi hết bộ nhớ, <code>freemem</code> có thể còn đúng 1 trang?</summary>

`uvmalloc` gọi `kalloc` lấy trang dữ liệu trước, rồi `mappages` có thể phải `kalloc` thêm một trang page table. Nếu lần thứ hai thất bại, `uvmalloc` trả trang dữ liệu vừa lấy lại cho free list, nên còn đúng 1 trang trống.
</details>

<details><summary>7. Có cách nào lấy <code>freemem</code> trong O(1) không?</summary>

Có. Giữ một biến đếm trong `kmem`: giảm trong `kalloc`, tăng trong `kfree`, cả hai đều dưới cùng lock. Đổi lại, cách này thêm việc vào hai hàm được gọi rất thường xuyên. Duyệt danh sách (O(n), khoảng 32 nghìn trang) thì đơn giản hơn, và `sysinfo` cũng hiếm khi được gọi.
</details>

<details><summary>8. Vì sao <code>sbrk(PGSIZE)</code> đôi khi tốn 2 trang?</summary>

Một trang page table cấp 0 có 512 PTE, phủ được 512 × 4KB = 2MB địa chỉ ảo. Khi heap mới vượt sang vùng 2MB tiếp theo, `mappages` (qua `walk` với `alloc = 1`) phải cấp thêm một trang page table cấp 0, nên tốn 1 trang dữ liệu cộng 1 trang page table.
</details>
