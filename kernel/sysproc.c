#include "types.h"
#include "riscv.h"
#include "param.h"
#include "defs.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "sysinfo.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return wait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int n;

  argint(0, &n);
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;


  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}


#ifdef LAB_PGTBL
int
sys_pgpte(void)
{
  uint64 va;
  struct proc *p;  

  p = myproc();
  argaddr(0, &va);
  pte_t *pte = pgpte(p->pagetable, va);
  if(pte != 0) {
      return (uint64) *pte;
  }
  return 0;
}
#endif

#ifdef LAB_PGTBL
int
sys_kpgtbl(void)
{
  struct proc *p;  

  p = myproc();
  vmprint(p->pagetable);
  return 0;
}
#endif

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


uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}


uint64
sys_sysinfo(void)
{
  uint64 addr;
  int nfile, nproc;
  struct proc *p = myproc();

  argaddr(0, &addr);

  nfile = filecollect(addr);
  if(nfile < 0)
    return -1;

  nproc = proccollect(addr);
  if(nproc < 0)
    return -1;

  if(copyout(p->pagetable, addr + __builtin_offsetof(struct sysinfo, nfile), (char *)&nfile, sizeof(nfile)) < 0)
    return -1;

  if(copyout(p->pagetable, addr + __builtin_offsetof(struct sysinfo, nproc), (char *)&nproc, sizeof(nproc)) < 0)
    return -1;

  uint64 freemem = kfreemem();
  if(copyout(p->pagetable, addr + __builtin_offsetof(struct sysinfo, freemem), (char *)&freemem, sizeof(freemem)) < 0)
    return -1;

  return 0;
}
