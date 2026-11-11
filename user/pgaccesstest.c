#include "kernel/param.h"
#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/memlayout.h"
#include "user/user.h"

// Tests for pgaccess(base, len, mask).
// usage: pgaccesstest          run all tests
//        pgaccesstest 2 5      run only tests 2 and 5

int npass, nfail;

void
check(int ok, char *msg)
{
  if(ok)
    npass++;
  else
    nfail++;
  printf(ok ? "  [PASS] %s\n" : "  [FAIL] %s\n", msg);
}

// Check that a bitmask has the expected value and print both in hex.
void
checkmask(char *msg, uint64 got, uint64 want)
{
  check(got == want, msg);
  if(got != want)
    printf("         got 0x%lx, expected 0x%lx\n", got, want);
}

// pgaccess that must succeed; returns the bitmask.
uint64
access(void *base, int len)
{
  uint64 mask = 0;

  if(pgaccess(base, len, &mask) < 0){
    printf("  [FAIL] pgaccess(%p, %d) returned -1\n", base, len);
    nfail++;
  }
  return mask;
}

// n new page-aligned pages from sbrk. They are zero-filled by the kernel.
char*
newpages(int n)
{
  char *top = sbrk(0);

  sbrk(PGROUNDUP((uint64)top) - (uint64)top);
  return sbrk(n * PGSIZE);
}

void
test_fresh(void)
{
  char *buf = newpages(8);

  // uvmalloc() zeroes new pages through their physical address,
  // so the user PTEs have never been used: PTE_A is still 0.
  checkmask("new sbrk pages are not accessed yet", access(buf, 8), 0);
}

// Same scenario as pgaccess_test() of the MIT lab: buffer from malloc,
// so it is not page-aligned.
void
test_basic(void)
{
  char *buf = malloc(32 * PGSIZE);

  access(buf, 32);   // clear what malloc touched
  buf[PGSIZE * 1] += 1;
  buf[PGSIZE * 2] += 1;
  buf[PGSIZE * 30] += 1;
  checkmask("write to pages 1, 2, 30 -> bits 1, 2, 30", access(buf, 32),
            (1L << 1) | (1L << 2) | (1L << 30));
  checkmask("second call: bits were cleared", access(buf, 32), 0);
  free(buf);
}

void
test_read_write(void)
{
  char *buf = newpages(4);
  volatile char c;

  access(buf, 4);
  c = buf[PGSIZE * 1];        // read only
  (void)c;
  buf[PGSIZE * 3] = 1;        // write only
  checkmask("a read sets the bit as well as a write", access(buf, 4),
            (1L << 1) | (1L << 3));
}

void
test_boundary(void)
{
  char *buf = newpages(4);

  access(buf, 4);
  buf[2 * PGSIZE - 1] = 1;    // last byte of page 1
  buf[2 * PGSIZE] = 1;        // first byte of page 2
  checkmask("last byte of page 1 and first byte of page 2", access(buf, 4),
            (1L << 1) | (1L << 2));
}

void
test_64(void)
{
  char *buf = newpages(64);

  access(buf, 64);
  buf[0] = 1;
  buf[63 * PGSIZE] = 1;
  checkmask("64 pages: bits 0 and 63", access(buf, 64), 1L | (1L << 63));
}

void
test_mask_size(void)
{
  char *buf = newpages(9);
  unsigned char m[4];

  access(buf, 9);
  buf[0] = 1;
  buf[8 * PGSIZE] = 1;
  m[0] = m[1] = m[2] = m[3] = 0xAA;
  check(pgaccess(buf, 9, m) == 0, "pgaccess(len 9) succeeds");
  check(m[0] == 0x01 && m[1] == 0x01, "len 9 -> 2 bytes: bit 0 in byte 0, bit 8 in byte 1");
  check(m[2] == 0xAA && m[3] == 0xAA, "bytes after ceil(9 / 8) = 2 are untouched");
}

void
test_unaligned(void)
{
  char *buf = newpages(3);

  access(buf, 3);
  buf[1] = 1;
  // base = buf + 100 is rounded down to buf, so page 0 is bit 0.
  checkmask("base not page-aligned is rounded down", access(buf + 100, 3), 1L);
}

void
test_unmapped(void)
{
  char *buf = newpages(2);

  access(buf, 2);
  buf[PGSIZE] = 1;
  // Pages 2..5 are above the heap end: not mapped.
  checkmask("unmapped pages above the heap read as 0", access(buf, 6), 1L << 1);
}

void
test_kernel_only(void)
{
  char c;
  uint64 guard = PGROUNDDOWN((uint64)&c) - PGSIZE;

  checkmask("stack guard page (no PTE_U) reads as 0", access((void *)guard, 1), 0);
  checkmask("trapframe and trampoline (no PTE_U) read as 0",
            access((void *)TRAPFRAME, 2), 0);
}

void
test_text_stack(void)
{
  volatile char c;

  access((void *)test_text_stack, 1);
  // Returning from pgaccess fetches instructions from this page again.
  checkmask("code page that is running is accessed again at once",
            access((void *)test_text_stack, 1), 1);
  access((void *)&c, 1);
  c = 1;
  checkmask("stack page after a write to a local variable",
            access((void *)&c, 1), 1);
}

void
test_badargs(void)
{
  char *buf = newpages(2);
  uint64 mask;

  check(pgaccess(buf, 0, &mask) == -1, "len 0 -> -1");
  check(pgaccess(buf, -1, &mask) == -1, "len -1 -> -1");
  check(pgaccess(buf, 65, &mask) == -1, "len 65 (over the limit of 64) -> -1");
  check(pgaccess((void *)MAXVA, 1, &mask) == -1, "base = MAXVA -> -1");
  check(pgaccess((void *)(MAXVA - PGSIZE), 2, &mask) == -1, "range runs past MAXVA -> -1");
  check(pgaccess(buf, 2, 0) == -1, "mask = 0 (read-only text page) -> -1");
  check(pgaccess(buf, 2, (void *)0xeaeb0b5b00002f5eULL) == -1, "mask above MAXVA -> -1");

  access(buf, 2);
  buf[0] = 1;
  check(pgaccess(buf, 2, (void *)TRAPFRAME) == -1, "mask in the trapframe -> -1");
  checkmask("a failed call does not clear the bits", access(buf, 2), 1L);
}

void
test_fork(void)
{
  char *buf = newpages(4);
  int pid, status;

  access(buf, 4);
  pid = fork();
  if(pid == 0){
    buf[3 * PGSIZE] = 1;
    exit(access(buf, 4) == (1L << 3) ? 0 : 1);
  }
  wait(&status);
  check(status == 0, "child sees its own access to page 3");
  checkmask("parent: child's access is in the child's page table only", access(buf, 4), 0);
}

void
test_syscall_write(void)
{
  char *buf = newpages(2);
  int p[2];

  pipe(p);
  write(p[1], "x", 1);
  access(buf, 2);
  read(p[0], buf + PGSIZE, 1);   // kernel writes page 1 with copyout()
  close(p[0]);
  close(p[1]);
  // Not a PASS/FAIL check: copyout() writes through the physical address
  // (kernel page table), so the user PTE_A of page 1 is not set.
  printf("  [INFO] page written by read() via copyout: mask = 0x%lx\n", access(buf, 2));
}

struct test {
  void (*fn)(void);
  char *name;
} tests[] = {
  { test_fresh,         "new pages" },
  { test_basic,         "MIT pgaccess_test: malloc buffer, pages 1, 2, 30" },
  { test_read_write,    "read and write" },
  { test_boundary,      "page boundary" },
  { test_64,            "64 pages" },
  { test_mask_size,     "bytes written to mask" },
  { test_unaligned,     "base not page-aligned" },
  { test_unmapped,      "unmapped pages" },
  { test_kernel_only,   "pages without PTE_U" },
  { test_text_stack,    "code and stack pages" },
  { test_badargs,       "bad arguments" },
  { test_fork,          "fork" },
  { test_syscall_write, "write by the kernel (information only)" },
};
#define NTEST ((int)(sizeof(tests) / sizeof(tests[0])))

void
runtest(int t)
{
  printf("== test %d: %s ==\n", t, tests[t-1].name);
  tests[t-1].fn();
}

int
main(int argc, char *argv[])
{
  printf("pgaccesstest: start\n");
  if(argc < 2){
    for(int t = 1; t <= NTEST; t++)
      runtest(t);
  } else {
    for(int i = 1; i < argc; i++){
      int t = atoi(argv[i]);
      if(t < 1 || t > NTEST){
        printf("pgaccesstest: no test %s (1..%d)\n", argv[i], NTEST);
        continue;
      }
      runtest(t);
    }
  }
  printf("pgaccesstest: %d passed, %d failed\n", npass, nfail);
  if(nfail > 0){
    printf("pgaccesstest: FAIL\n");
    exit(1);
  }
  printf("pgaccesstest: OK\n");
  exit(0);
}
