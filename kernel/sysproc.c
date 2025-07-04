#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "date.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"

uint64
sys_exit(void)
{
  int n;
  if(argint(0, &n) < 0)
    return -1;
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
  if(argaddr(0, &p) < 0)
    return -1;
  return wait(p);
}

uint64
sys_sbrk(void)
{
  int addr;
  int n;

  if(argint(0, &n) < 0)
    return -1;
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

  if(argint(0, &n) < 0)
    return -1;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(myproc()->killed){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  backtrace();
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  if(argint(0, &pid) < 0)
    return -1;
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

uint64 sys_sigalarm(void){
  int period;
  uint64 cb;
  struct proc *p = myproc();
  // if(p->alarm_period != 0)return 0;
  //获取参数
  argint(0, &period);
  argaddr(1, &cb);
  // printf("sys_sigalarm(%d, %d)\n", period, cb);
  //设置proc，保存系统调用参数
  if(period != 0){
    if(p->alarm_trapframe == 0){
        if((p->alarm_trapframe = (struct trapframe *)kalloc()) == 0){
        printf("sys_sigalarm kalloc failed\n");
        return -1;
      }
    }
    p->alarm_ticks = 0;
    p->alarm_period = period;
    p->alarm_cb = cb;
    p->alarm_cb_executing = 0;
  } else {
    p->alarm_ticks = 0;
    p->alarm_period = 0;
    p->alarm_cb = 0;
    p->alarm_cb_executing = 0;
  }
  return 0;
}

uint64 sys_sigreturn(void){
  // printf("sys_sigreturn\n");
  struct proc *p = myproc();
  if(p->alarm_period == 0){
    p->alarm_cb_executing = 0;
    *(p->trapframe) = *(p->alarm_trapframe);
    kfree((void*)p->alarm_trapframe);
    p->alarm_trapframe = 0;
  } else {
    p->alarm_cb_executing = 0;
    *(p->trapframe) = *(p->alarm_trapframe);
  }
  return 0;
}
