# Vai A: Bài 3, system call `pgaccess` (4 điểm)

## Đề yêu cầu gì

Cài đặt `int pgaccess(void *base, int len, void *mask)`:

- `base`: địa chỉ ảo của trang user đầu tiên cần kiểm tra.
- `len`: số trang cần kiểm tra.
- `mask`: địa chỉ user của buffer nhận kết quả, dạng bitmask. Bit i ứng với trang thứ i, trang đầu tiên là bit thấp nhất (LSB).

Bit bằng 1 nghĩa là trang đó đã được truy cập (đọc, ghi hoặc chạy lệnh) kể từ lần kiểm tra trước. Ngoài ra phải có chương trình test, đề yêu cầu "test as many test cases as possible".

Lưu ý: `user/pgtbltest.c` trên nhánh `pgtbl` (bản MIT 2024) **không có** `pgaccess_test`, nên phải tự viết chương trình test.

## Đọc trước

- Mục 4 của `00-chung.md`: cấu trúc PTE, bit A, `walk()`.
- `kernel/vm.c`: `walk()` và `copyout()`.
- RISC-V Privileged Spec, phần Sv39, đoạn nói về bit A và D.

## Các bước

### Bước 1: định nghĩa `PTE_A` (`kernel/riscv.h`)

Thêm ngay dưới `PTE_U`:

```c
#define PTE_A (1L << 6) // accessed: set by hardware on every read, write or fetch
```

Theo spec, thứ tự bit là V=0, R=1, W=2, X=3, U=4, G=5, **A=6**, D=7.

### Bước 2: đăng ký syscall

Làm giống Lab0. Nhánh `pgtbl` đã có các khối `#ifdef LAB_PGTBL`, cứ thêm vào trong đó.

- `kernel/syscall.h`: `#define SYS_pgaccess  35`
- `kernel/syscall.c`: thêm `extern uint64 sys_pgaccess(void);` vào khối `#ifdef LAB_PGTBL` ở phần khai báo, và `[SYS_pgaccess] sys_pgaccess,` vào khối `#ifdef LAB_PGTBL` trong mảng `syscalls[]`.
- `user/user.h`: thêm `int pgaccess(void *base, int len, void *mask);` vào khối `#ifdef LAB_PGTBL`.
- `user/usys.pl`: thêm `entry("pgaccess");`

### Bước 3: viết `sys_pgaccess()` (`kernel/sysproc.c`)

Thêm vào sau `sys_kpgtbl`:

```c
#ifdef LAB_PGTBL
#define PGACCESS_MAX 64   // at most 64 pages, so the bitmask fits in a uint64

// PTE of a user page at va, or 0 if va is unmapped or kernel-only
// (stack guard page, trapframe, trampoline).
static pte_t*
userpte(pagetable_t pagetable, uint64 va)
{
  pte_t *pte = walk(pagetable, va, 0);

  if(pte == 0 || (*pte & PTE_V) == 0 || (*pte & PTE_U) == 0)
    return 0;
  return pte;
}

// pgaccess(base, len, mask): report which of the len pages starting at base
// were accessed since the last call. Bit i of the bitmask is page i.
// Returns 0, or -1 on bad arguments.
int
sys_pgaccess(void)
{
  uint64 base, umask;
  int len;
  uint64 mask = 0;
  pte_t *pte;
  struct proc *p = myproc();

  argaddr(0, &base);
  argint(1, &len);
  argaddr(2, &umask);

  if(len <= 0 || len > PGACCESS_MAX)
    return -1;
  base = PGROUNDDOWN(base);
  // walk() panics on va >= MAXVA, so every page must be below it.
  if(base >= MAXVA || len > (MAXVA - base) / PGSIZE)
    return -1;

  // Pass 1: read the access bits.
  for(int i = 0; i < len; i++){
    pte = userpte(p->pagetable, base + (uint64)i * PGSIZE);
    if(pte && (*pte & PTE_A))
      mask |= 1L << i;
  }

  // Copy only the bytes that hold len bits: ceil(len / 8).
  // On failure nothing has been cleared yet, so no access is lost.
  if(copyout(p->pagetable, umask, (char *)&mask, (len + 7) / 8) < 0)
    return -1;

  // Pass 2: clear the bits just reported, so the next call only sees
  // new accesses. The TLB is flushed by userret (trampoline.S) before
  // returning to user space, so the hardware will set PTE_A again.
  for(int i = 0; i < len; i++){
    if(mask & (1L << i)){
      pte = userpte(p->pagetable, base + (uint64)i * PGSIZE);
      *pte &= ~PTE_A;
    }
  }
  return 0;
}
#endif
```

Vì sao viết như vậy:

| Chỗ | Lý do |
|---|---|
| `len` trong khoảng 1..64 | Đề cho phép đặt giới hạn trên. Bitmask nằm gọn trong một `uint64` ở stack của kernel, nên không cần cấp phát. Giới hạn này cũng giữ cho vòng lặp trong kernel ngắn. |
| `PGROUNDDOWN(base)` | `base` có thể không chia hết cho PGSIZE, ví dụ khi lấy từ `malloc`. "Trang 0" là trang chứa `base`. `walk()` chỉ dùng bit 12 trở lên nên không làm tròn vẫn tìm đúng PTE. Nhưng phép kiểm tra `MAXVA` ở dòng dưới đếm số trang, nên `base` phải được làm tròn trước. Ví dụ `base = MAXVA - PGSIZE + 100` (nằm trong trang trampoline) với `len = 1` sẽ bị từ chối oan nếu không làm tròn. |
| Kiểm tra `MAXVA` | `walk()` panic nếu `va >= MAXVA`. Nếu thiếu dòng này, user có thể làm sập kernel. |
| Bỏ qua trang không có `PTE_V` hoặc `PTE_U` | Trang chưa map hoặc trang chỉ kernel dùng (guard page, trapframe, trampoline) thì báo 0, không tính là lỗi. User không có quyền với các trang này, nên cũng không được xóa bit của chúng. |
| Chỉ chép `ceil(len/8)` byte | Nếu user chỉ cấp 1 byte cho `len <= 8` thì không được ghi đè sang byte kế tiếp. RISC-V là little-endian, nên byte đầu của `mask` chứa bit 0..7, đúng thứ tự cần. |
| Chép kết quả trước, xóa bit sau | Nếu `copyout` lỗi (con trỏ `mask` sai) mà bit đã bị xóa thì thông tin truy cập bị mất luôn. Làm hai lượt thì lỗi xảy ra mà không mất gì. |
| Phải xóa `PTE_A` | Nếu không xóa, bit A giữ nguyên 1 mãi, lần gọi sau không phân biệt được truy cập mới hay cũ. |
| Không cần `sfence.vma` | TLB có thể giữ bản dịch cũ (có A = 1), khi đó phần cứng sẽ không đi lại page table để bật A lần nữa. Nhưng `userret` trong `trampoline.S` đã chạy `sfence.vma` trước khi về user, nên TLB đã được flush. |

### Bước 4: chương trình test `user/pgaccesstest.c`

Lấy file đầy đủ từ patch (cách lấy file patch ở mục 7 của `00-chung.md`):

```
git apply --include='user/pgaccesstest.c' ../loi-giai.patch
```

Rồi thêm `$U/_pgaccesstest\` vào khối `ifeq ($(LAB),pgtbl)` trong `Makefile`. Nên đọc hiểu từng test, vì thầy sẽ hỏi.

| # | Kịch bản | Kết quả mong đợi | Ý nghĩa |
|---|---|---|---|
| 1 | Trang mới cấp bằng `sbrk` | mask = 0 | Kernel xóa trang về 0 qua địa chỉ vật lý, không đi qua PTE của user |
| 2 | Test gốc của MIT: `malloc` 32 trang, ghi vào trang 1, 2, 30 | bit 1, 2, 30; gọi lần hai được 0 | Đúng bitmask, và bit được xóa sau mỗi lần gọi |
| 3 | Chỉ đọc trang 1, chỉ ghi trang 3 | bit 1 và 3 | Đọc cũng bật A (D thì chỉ bật khi ghi) |
| 4 | Byte cuối của trang 1, byte đầu của trang 2 | bit 1 và 2 | Biên trang |
| 5 | 64 trang, chạm trang 0 và 63 | `1 \| 1<<63` | Giới hạn trên, bit cao nhất |
| 6 | `len = 9`, buffer 4 byte đặt sẵn giá trị 0xAA | chỉ 2 byte đầu bị ghi | Chép đúng `ceil(len/8)` byte |
| 7 | `base = buf + 100` | bit 0 | Làm tròn `base` xuống |
| 8 | Dải trang vượt qua đỉnh heap | trang chưa map báo 0 | Không lỗi khi có trang chưa map |
| 9 | Guard page, trapframe | 0 | Trang không có U |
| 10 | Trang code đang chạy, trang stack | 1 | Lấy lệnh (fetch) cũng bật A |
| 11 | Tham số sai: `len` bằng 0, -1, 65; `base >= MAXVA`; `mask` không hợp lệ | -1; gọi lỗi không làm mất bit | Kiểm tra tham số |
| 12 | `fork`: con chạm trang 3 | con thấy bit 3, cha không thấy | Mỗi process có page table riêng |
| 13 | `read()` ghi vào trang 1 qua `copyout` | mask = 0 (chỉ in INFO) | Hạn chế: kernel ghi qua địa chỉ vật lý nên không bật A |

Chạy `pgaccesstest`, kết quả phải là `26 passed, 0 failed`.

## Thử phá để hiểu

Mỗi lần sửa một chỗ, chạy lại `pgaccesstest`, xem kết quả rồi trả code về như cũ.

1. Bỏ lượt 2 (không xóa `PTE_A`): ít nhất test 2 fail ở dòng "second call". Xem thêm test nào fail nữa và giải thích vì sao.
2. Bỏ kiểm tra `MAXVA`: test 11 làm kernel `panic: walk`.
3. Luôn chép 8 byte: test 6 fail ở dòng "bytes after ... untouched".
4. Xóa bit trước rồi mới `copyout`: test 11 fail ở dòng "a failed call does not clear the bits".
5. Bỏ `PGROUNDDOWN`: các test vẫn pass, vì `walk()` bỏ qua 12 bit offset. Tự giải thích vì sao vẫn nên giữ dòng này (xem bảng "vì sao" ở trên).

## Viết báo cáo

- `51-pgaccess.tex`: các tham số; giới hạn 64 trang và lý do; làm tròn `base`; cách xử lý trang chưa map hoặc trang không có U; hai lượt "đọc, chép ra, rồi xóa"; chép `ceil(len/8)` byte.
- `52-pte-a.tex`: vì sao A là bit 6; ai bật A (phần cứng, QEMU giả lập, mỗi khi dịch địa chỉ mà A đang bằng 0); ai xóa (kernel, trong `pgaccess`); vì sao phải xóa; chuyện TLB và `sfence.vma` ở `userret`; hạn chế khi kernel ghi qua `copyout`.
- `83-kiemthu-pgaccess.tex`: bảng các kịch bản như trên cùng một đoạn output thật.
- Không dán code (đề cấm).

## Câu hỏi vấn đáp

<details><summary>1. Vì sao <code>PTE_A</code> là <code>1L &lt;&lt; 6</code>?</summary>

Theo RISC-V Privileged Spec, bit 6 của PTE là A (accessed). Thứ tự các bit là V, R, W, X, U, G, A, D, tương ứng bit 0 tới bit 7.
</details>

<details><summary>2. Ai bật bit A, ai xóa nó?</summary>

Phần cứng bật bit A, ở đây là QEMU giả lập: khi bộ duyệt page table dịch một địa chỉ (lúc TLB miss) mà A đang bằng 0, nó ghi A = 1 vào PTE. Kernel thì xóa bit A trong `sys_pgaccess`. Spec còn cho phép một cách khác là phần cứng gây page fault để OS tự bật A, nhưng QEMU bật trực tiếp; test 2 và test 3 chứng minh điều đó.
</details>

<details><summary>3. Nếu không xóa A thì sao?</summary>

A sẽ giữ giá trị 1 mãi. Mỗi lần gọi đều báo mọi trang từng được chạm, nên không biết được trang nào vừa được truy cập kể từ lần trước.
</details>

<details><summary>4. TLB liên quan gì tới việc xóa A?</summary>

TLB có thể vẫn giữ bản dịch của trang. Khi đó lần truy cập sau không cần đi page table, và bit A trong bộ nhớ sẽ không được bật lại. Vì vậy sau khi xóa A cần flush TLB bằng `sfence.vma`. Trong xv6, `userret` (trampoline.S) đã chạy `sfence.vma` mỗi lần quay về user, nên `sys_pgaccess` không cần tự làm.
</details>

<details><summary>5. Vì sao trang do <code>read()</code> ghi vào không có bit A?</summary>

`read()` ghi dữ liệu bằng `copyout()`. Hàm này tìm địa chỉ vật lý của trang rồi `memmove` qua page table của kernel, nơi bộ nhớ vật lý được ánh xạ thẳng. PTE của user không được dùng nên không bị bật A. Vì lý do tương tự, trang mới cấp bằng `sbrk` có A bằng 0, dù kernel đã ghi 0 vào cả trang.
</details>

<details><summary>6. Vì sao có giới hạn 64 trang? Muốn quét nhiều hơn thì làm sao?</summary>

Với giới hạn 64, bitmask nằm gọn trong một `uint64` trên stack của kernel, vòng lặp trong kernel cũng ngắn. Muốn quét nhiều hơn thì user gọi nhiều lần, mỗi lần 64 trang. Một cách khác là cấp buffer bằng `kalloc` và chép ra từng phần.
</details>

<details><summary>7. <code>walk()</code> trả về gì? Vì sao phải kiểm tra thêm <code>PTE_V</code>?</summary>

Với `alloc = 0`, `walk()` trả về địa chỉ của PTE cấp 0. Nếu trang page table cấp trên chưa tồn tại thì nó trả về 0. Nhưng kể cả khi trang page table cấp 0 đã có, PTE bên trong vẫn có thể chưa hợp lệ (V = 0), nên phải kiểm tra `PTE_V`.
</details>

<details><summary>8. Đọc có bật D không? Ghi thì sao?</summary>

Đọc hoặc lấy lệnh chỉ bật A. Ghi thì bật cả A và D.
</details>

<details><summary>9. Sau <code>fork</code>, process con có thấy các truy cập của cha không?</summary>

`uvmcopy` sao chép cả các cờ của PTE, gồm cả A, sang page table của con. Từ đó về sau, mỗi process có page table riêng nên bit A của bên này không ảnh hưởng bên kia (test 12).
</details>
