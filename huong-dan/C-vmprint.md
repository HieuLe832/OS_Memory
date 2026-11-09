# Vai C: Bài 2, in page table (4 điểm)

## Đề yêu cầu gì

1. Viết `vmprint(pagetable_t)` trong kernel, in page table theo đúng định dạng của đề:
   ```
   page table 0x0000000087f6b000
    ..0: pte 0x0000000021fd9c01 pa 0x0000000087f67000
    .. ..0: pte 0x0000000021fd9801 pa 0x0000000087f66000
    .. .. ..0: pte 0x0000000021fda01b pa 0x0000000087f68000
   ```
   Mỗi PTE hợp lệ in một dòng, kể cả PTE trỏ tới page table cấp dưới. Số cụm `" .."` ở đầu dòng bằng độ sâu. Không in PTE không hợp lệ.
2. Cho người dùng **chọn** in page table của process khi `exec`. `exec` bình thường vẫn chạy như cũ và không in gì. Gợi ý của đề: gọi `vmprint(p->pagetable)` trong `exec.c` ngay trước `return argc`.
3. **Giải thích từng trang lá** trong output: trang đó chứa gì và các bit quyền của nó.

Lưu ý: bản MIT 2024 của nhánh `pgtbl` in theo địa chỉ ảo (`..0x0000000000000000:`), khác với đề của lớp. Ta làm **theo đề của lớp** (in chỉ số). Script `grade-lab-pgtbl` của MIT kiểm tra theo định dạng của MIT, nên không dùng script đó để chấm bài này. `pgtbltest` cũng không chạy hết được, vì nó crash ở `ugetpid_test`, một bài MIT mà lớp không yêu cầu.

## Đọc trước

- Mục 4 của `00-chung.md`: Sv39, cấu trúc PTE, layout của process.
- `kernel/vm.c`: `freewalk()`. Hàm này duyệt đệ quy page table giống hệt cách `vmprint` cần làm.
- `kernel/exec.c`: toàn bộ hàm `exec()`, nhất là đoạn "Commit to the user image".
- `kernel/sysfile.c`: `sys_exec()`.

## Các bước

### Bước 1: `vmprint()` (`kernel/vm.c`)

Thay hàm rỗng có sẵn trong khối `#ifdef LAB_PGTBL` bằng:

```c
#ifdef LAB_PGTBL
// Print the valid PTEs of one page-table page, then recurse into
// the page-table pages they point to. depth is 1 for the top level.
static void
vmprintwalk(pagetable_t pagetable, int depth)
{
  for(int i = 0; i < 512; i++){
    pte_t pte = pagetable[i];
    if((pte & PTE_V) == 0)
      continue;
    for(int j = 0; j < depth; j++)
      printf(" ..");
    printf("%d: pte %p pa %p\n", i, (void *)pte, (void *)PTE2PA(pte));
    // R, W and X all zero: this PTE points to a lower-level page table.
    if((pte & (PTE_R|PTE_W|PTE_X)) == 0)
      vmprintwalk((pagetable_t)PTE2PA(pte), depth + 1);
  }
}

void
vmprint(pagetable_t pagetable) {
  printf("page table %p\n", pagetable);
  vmprintwalk(pagetable, 1);
}
#endif
```

- `%p` của `printf` trong kernel in `0x` kèm đủ 16 chữ số hex, đúng định dạng đề yêu cầu.
- Gọi đệ quy dựa vào điều kiện R = W = X = 0 (PTE non-leaf), giống `freewalk()`. Không dựa vào số cấp, nên nếu có superpage (PTE leaf ở cấp 1) thì hàm vẫn in đúng.
- Prototype `void vmprint(pagetable_t);` đã có sẵn trong `kernel/defs.h` của nhánh `pgtbl`.

### Bước 2: cơ chế "chỉ in khi người dùng muốn"

Ý tưởng giống `trace` ở Lab0. Process đặt một **cờ** bằng syscall, rồi `exec` kiểm tra cờ đó. Chương trình user `pgprint` đặt cờ rồi `exec` chương trình cần xem:

```
$ pgprint echo hi      # in page table của echo, sau đó echo chạy bình thường
$ echo hi              # không in gì
```

**a) Cờ trong `struct proc`** (`kernel/proc.h`, đặt dưới `nsched`):

```c
  int printpgtbl;              // If non-zero, next exec() prints the new page table
```

Trong `freeproc()` (`kernel/proc.c`) thêm `p->printpgtbl = 0;`, để slot process lần sau được dùng lại sẽ bắt đầu với cờ bằng 0.

**b) Syscall `pgprint(int on)`** (số 36), đăng ký giống Lab0:

- `kernel/syscall.h`: `#define SYS_pgprint   36`
- `kernel/syscall.c`: thêm `extern uint64 sys_pgprint(void);` và `[SYS_pgprint] sys_pgprint,` vào các khối `#ifdef LAB_PGTBL`.
- `user/user.h`: thêm `int pgprint(int on);` vào khối `#ifdef LAB_PGTBL`.
- `user/usys.pl`: thêm `entry("pgprint");`

Trong `kernel/sysproc.c`:

```c
#ifdef LAB_PGTBL
// pgprint(on): ask the next exec() of this process to print its page table.
int
sys_pgprint(void)
{
  int on;

  argint(0, &on);
  myproc()->printpgtbl = (on != 0);
  return 0;
}
#endif
```

**c) In trong `exec()`** (`kernel/exec.c`), ngay sau `proc_freepagetable(oldpagetable, oldsz);` và trước `return argc;`:

```c
#ifdef LAB_PGTBL
  // Print only when the program asked for it with pgprint(1).
  // The flag is one-shot: later execs run without printing.
  if(p->printpgtbl){
    p->printpgtbl = 0;
    vmprint(p->pagetable);
  }
#endif
```

**d) Chương trình `user/pgprint.c`**, rồi thêm `$U/_pgprint\` vào khối `ifeq ($(LAB),pgtbl)` của `Makefile`:

```c
#include "kernel/types.h"
#include "user/user.h"

// usage: pgprint program [args...]
// Runs program like the shell does, but the kernel prints the page table
// of program at the end of exec(). Without pgprint, exec prints nothing.
int
main(int argc, char *argv[])
{
  if(argc < 2){
    fprintf(2, "usage: pgprint program [args...]\n");
    exit(1);
  }
  pgprint(1);
  exec(argv[1], &argv[1]);
  fprintf(2, "pgprint: exec %s failed\n", argv[1]);
  exit(1);
}
```

Các lựa chọn thiết kế, cần ghi vào báo cáo và hiểu để trả lời vấn đáp:

| Lựa chọn | Lý do |
|---|---|
| In sau đoạn "Commit to the user image" | Từ chỗ đó `p->pagetable` mới là page table mới. In sớm hơn thì sẽ in page table cũ (của `pgprint`). Còn nếu `exec` thất bại thì không in gì. |
| Cờ dùng một lần (xóa ngay khi in) | Chỉ in page table của đúng chương trình mà `pgprint` chạy. Nếu chương trình đó lại `exec` tiếp thì không in nữa. |
| `fork` không chép cờ | `pgprint sh` chỉ in page table của `sh`; các lệnh gõ trong shell con đó không bị in. Khác với `trace` của Lab0, vốn cố ý cho con kế thừa mask. |
| Dùng syscall riêng thay vì sửa `exec` | Không đổi giao diện của `exec`. Mọi chương trình cũ vẫn chạy như trước. |

Các cách khác cũng được, có thể nêu trong báo cáo:
- Chỉ in khi `p->pid == 1`: đây là đề MIT năm 2020, nhưng người dùng không chọn được.
- Thêm một syscall `exec` thứ hai (ví dụ `execprint(path, argv)`): phải chép lại phần đọc tham số của `sys_exec`.

### Bước 3: chạy thử

```
$ pgprint echo hi
page table 0x0000000087ec6000
 ..0: pte 0x0000000021fabc01 pa 0x0000000087eaf000
 .. ..0: pte 0x0000000021fac001 pa 0x0000000087eb0000
 .. .. ..0: pte 0x0000000021fc841b pa 0x0000000087f21000
 .. .. ..1: pte 0x0000000021fb1417 pa 0x0000000087ec5000
 .. .. ..2: pte 0x0000000021fb1007 pa 0x0000000087ec4000
 .. .. ..3: pte 0x0000000021fb0c17 pa 0x0000000087ec3000
 ..255: pte 0x0000000021fc9001 pa 0x0000000087f24000
 .. ..511: pte 0x0000000021fc8c01 pa 0x0000000087f23000
 .. .. ..510: pte 0x0000000021fc9407 pa 0x0000000087f25000
 .. .. ..511: pte 0x000000002000180b pa 0x0000000080006000
hi
$ echo plain
plain
```

Các trường hợp cần thử, để ghi vào `82-kiemthu-vmprint.tex`:

| Lệnh | Mong đợi |
|---|---|
| `pgprint echo hi` | In page table, sau đó in `hi` |
| `echo hi` | Chỉ in `hi` |
| `pgprint sh`, rồi gõ `echo nested` trong shell con | In page table của `sh` một lần; `echo nested` không in page table |
| `pgprint sh` so với `pgprint echo hi` | `sh` lớn hơn: text chiếm 2 trang (0 và 1), data ở trang 2, guard ở trang 3, stack ở trang 4 |
| `pgprint nosuchprog` | `pgprint: exec nosuchprog failed`, không in page table |
| `pgprint` (không có tham số) | In dòng usage |

Địa chỉ vật lý ở máy khác sẽ khác, nhưng các chỉ số và cờ thì phải giống.

## Giải thích các trang lá (phần chính của `43-leaf-pages.tex`)

Cờ của PTE là 10 bit thấp nhất (`PTE_FLAGS(pte) = pte & 0x3FF`). Ví dụ `0x...841b` có cờ là `0x01b`. Địa chỉ ảo được tính từ ba chỉ số: `va = L2 << 30 | L1 << 21 | L0 << 12`.

| Chỉ số (L2, L1, L0) | Địa chỉ ảo | Cờ | Bit | Nội dung |
|---|---|---|---|---|
| 0, 0, 0 | `0x0` | `0x01b` | V R X U | **Text** của `echo` (code và hằng số). Có X để chạy lệnh; không có W nên không ghi được vào code; có U để user mode dùng được. |
| 0, 0, 1 | `0x1000` | `0x017` | V R W U | **Data và bss** (biến toàn cục). Ghi được, không có X nên không chạy lệnh được. |
| 0, 0, 2 | `0x2000` | `0x007` | V R W | **Guard page**. `exec` gọi `uvmclear` để xóa U: user chạm vào là page fault. Nhờ vậy khi stack tràn xuống, process bị lỗi ngay chứ không ghi đè lên data. |
| 0, 0, 3 | `0x3000` | `0x017` | V R W U | **User stack** (1 trang, `USERSTACK = 1`). Ở đỉnh stack có các chuỗi tham số và mảng `argv` do `exec` đặt vào. |
| 255, 511, 510 | `0x3fffffe000` | `0x007` | V R W | **Trapframe** (`TRAPFRAME`). Khi trap, trampoline lưu thanh ghi user vào đây. Không có U nên user không đọc hay sửa được. |
| 255, 511, 511 | `0x3ffffff000` | `0x00b` | V R X | **Trampoline** (`TRAMPOLINE = MAXVA - PGSIZE`). Code `uservec`/`userret` để chuyển giữa user và kernel. Trang này được map ở **cùng địa chỉ ảo** trong page table của mọi process và của kernel, nên khi đổi `satp` thì lệnh đang chạy vẫn hợp lệ. Có X, không có U (chỉ chạy ở supervisor mode). `pa = 0x80006000` nằm trong vùng code của kernel. |

Thêm vài nhận xét:

- Các PTE non-leaf (cấp 2 và cấp 1) chỉ có cờ `0x001`, tức chỉ V. R = W = X = 0 nghĩa là "trỏ tới page table cấp dưới".
- Không trang nào có A (bit 6, `0x40`) hay D (bit 7, `0x80`): lúc in, user chưa chạy lệnh nào. Kernel nạp code (`loadseg`) và đặt tham số (`copyout`) qua địa chỉ vật lý, không đi qua PTE của user.
- Chỉ số cao nhất ở cấp 2 là 255 chứ không phải 511, vì `MAXVA = 2^38`: xv6 bỏ 1 bit so với Sv39 để khỏi phải sign-extend.
- Đề ví dụ có thêm trang 509 (`0x013`, V R U). Đó là trang `USYSCALL` của bài `ugetpid` trong lab MIT, lớp không yêu cầu bài này nên output của ta không có.

## Thử phá để hiểu

1. Bỏ `if(p->printpgtbl)`, in vô điều kiện: lệnh nào cũng in page table, sai yêu cầu của đề.
2. Không xóa cờ, đồng thời chép cờ trong `fork()` (`np->printpgtbl = p->printpgtbl;`): `pgprint sh` rồi gõ `echo hi` trong shell con sẽ in page table của `echo`.
3. Chuyển đoạn in lên trước "Commit to the user image": page table in ra là của `pgprint`, không phải của chương trình mới.
4. Đổi điều kiện đệ quy thành `depth < 3`: output vẫn giống hệt. Hãy giải thích vì sao điều kiện dựa vào R/W/X vẫn tốt hơn (gợi ý: superpage là PTE leaf ở cấp 1).

## Viết báo cáo

- `41-vmprint.tex`: duyệt đệ quy, cách nhận ra PTE non-leaf, cách thụt đầu dòng theo độ sâu, `PTE2PA`.
- `42-exec-print.tex`: cơ chế cờ + syscall + chương trình `pgprint`; bảng lựa chọn thiết kế ở trên; các cách khác đã cân nhắc.
- `43-leaf-pages.tex`: output thật của máy mình cùng bảng giải thích như trên. Đây là yêu cầu bắt buộc của đề.
- `82-kiemthu-vmprint.tex`: bảng các trường hợp đã thử.

## Câu hỏi vấn đáp

<details><summary>1. Sv39 có mấy cấp? Mỗi trang page table có bao nhiêu PTE?</summary>

Sv39 có 3 cấp. Mỗi trang page table rộng 4096 byte và chứa 512 PTE, mỗi PTE 8 byte. Mỗi cấp dùng 9 bit của địa chỉ ảo làm chỉ số.
</details>

<details><summary>2. Làm sao phân biệt PTE leaf và non-leaf?</summary>

PTE có V = 1 mà R = W = X = 0 là non-leaf: nó trỏ tới page table cấp dưới. Nếu có ít nhất một trong R, W, X thì là leaf. `freewalk()` cũng dùng đúng điều kiện này.
</details>

<details><summary>3. Từ (255, 511, 511) tính ra địa chỉ ảo thế nào?</summary>

`255 << 30 | 511 << 21 | 511 << 12 = 0x3ffffff000`, tức là `MAXVA - PGSIZE`, chính là `TRAMPOLINE`.
</details>

<details><summary>4. Vì sao trampoline phải có cùng địa chỉ ảo trong user và kernel?</summary>

`uservec` và `userret` đổi thanh ghi `satp`, tức là đổi page table, ngay giữa đoạn code. Lệnh tiếp theo được lấy theo cùng địa chỉ ảo nhưng qua page table mới. Vì vậy trang code này phải được map giống nhau ở cả hai page table.
</details>

<details><summary>5. Vì sao guard page không có U?</summary>

Để user chạm vào là page fault. Khi stack tràn xuống dưới, process bị lỗi ngay chứ không âm thầm ghi đè lên data. Guard page được `uvmclear` xóa bit U trong `exec`.
</details>

<details><summary>6. Vì sao phải in sau khi "commit" mà không phải ở đầu <code>exec</code>?</summary>

Trước lúc commit, `p->pagetable` vẫn là page table cũ, còn page table mới đang được xây trong biến cục bộ `pagetable`. Ngoài ra `exec` có thể thất bại giữa chừng (`goto bad`). In sau khi commit thì chỉ in khi thành công, và in đúng page table mới.
</details>

<details><summary>7. Vì sao trong output không có bit A hay D?</summary>

Lúc in, user chưa chạy lệnh nào. Kernel nạp chương trình và tham số qua địa chỉ vật lý, dùng page table của kernel, nên PTE của user chưa bao giờ được phần cứng dùng tới.
</details>

<details><summary>8. Vì sao text không có W, data không có X?</summary>

Đó là quyền lấy từ ELF: `flags2perm` trong `exec.c` chuyển cờ của từng segment thành PTE_X/PTE_W, còn `uvmalloc` luôn thêm R và U. Code không ghi được nên không bị sửa nhầm hay bị chèn code; data không chạy được nên không thể nhảy vào chạy dữ liệu.
</details>

<details><summary>9. Process do <code>fork</code> tạo ra có kế thừa cờ không? Vì sao chọn như vậy?</summary>

Không. `fork` không chép cờ, và slot process mới luôn có cờ bằng 0 nhờ `freeproc`. Nhờ vậy chỉ đúng chương trình được `pgprint` chạy bị in page table, còn các process con của nó thì không.
</details>
