// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBUCKET 13
#define HASH(blockno) ((blockno) % NBUCKET)

struct {
  struct spinlock lock;
  struct buf buf[NBUF];

  //hash表
  struct buf table[NBUCKET];
  struct spinlock bucket_locks[NBUCKET]; // locks for each bucket
} bcache;

void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");
  for(int i = 0; i < NBUCKET; i++) {
    initlock(&bcache.bucket_locks[i], "bcache_bucket_lock");
    bcache.table[i].next = 0; // Initialize hash table entries
  }

  for(int i = 0; i != NBUF; i++){
    b = &bcache.buf[i];
    initsleeplock(&b->lock, "buffer");
    b->dev = -1;
    b->blockno = 0;
    b->refcnt = 0;
    b->lastuse = 0;
    
    b->next = bcache.table[0].next;
    bcache.table[0].next = b;
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;

  uint key = HASH(blockno);

  // acquire(&bcache.lock);
  acquire(&bcache.bucket_locks[key]);
  for(b = bcache.table[key].next; b != 0; b = b->next) {
    if(b->dev == dev && b->blockno == blockno) {
      // Found it.
      b->refcnt++;
      release(&bcache.bucket_locks[key]);
      // release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  release(&bcache.bucket_locks[key]);
  acquire(&bcache.lock);

  for(b = bcache.table[key].next; b != 0; b = b->next) {
    if(b->dev == dev && b->blockno == blockno) {
      acquire(&bcache.bucket_locks[key]);
      // Found it.
      b->refcnt++;
      release(&bcache.bucket_locks[key]);
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  struct buf *LRU_buf_prev = 0;
  int LRU_buf_bucket = -1;
  for(int i = 0; i < NBUCKET; i++) {
    acquire(&bcache.bucket_locks[i]);
    int founded = 0;
    for(b = &bcache.table[i]; b->next != 0; b = b->next) {
      if(b->next->refcnt == 0){
        if(LRU_buf_prev == 0 || b->next->lastuse < LRU_buf_prev->next->lastuse){
          LRU_buf_prev = b;
          founded = 1;
        }
      }
    }
    //一直持有LRU锁
    if(!founded){
      release(&bcache.bucket_locks[i]); 
    } else {
      if(LRU_buf_bucket != -1)
        release(&bcache.bucket_locks[LRU_buf_bucket]);
      LRU_buf_bucket = i;
    }
  }

  if(!LRU_buf_prev)
    panic("bget: no buffer");
  
  b = LRU_buf_prev->next;
  //持有两种锁：key桶锁和LRU桶锁（key == LRU_buf_bucket除外）
  if(LRU_buf_bucket != key){
    //驱逐
    LRU_buf_prev->next = LRU_buf_prev->next->next;
    release(&bcache.bucket_locks[LRU_buf_bucket]);
    acquire(&bcache.bucket_locks[key]);
    //添加到key桶
    b->next = bcache.table[key].next;
    bcache.table[key].next = b;
  }
  //
  b->dev = dev;
  b->blockno = blockno;
  b->refcnt = 1;
  b->valid = 0;
  release(&bcache.bucket_locks[key]);
  release(&bcache.lock);
  acquiresleep(&b->lock);
  return b;
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  uint key = HASH(b->blockno);

  acquire(&bcache.bucket_locks[key]);
  b->refcnt--;
  b->lastuse = ticks;
  release(&bcache.bucket_locks[key]);
}

void
bpin(struct buf *b) {
  uint key = HASH(b->blockno);
  acquire(&bcache.bucket_locks[key]);
  b->refcnt++;
  release(&bcache.bucket_locks[key]);
}

void
bunpin(struct buf *b) {
  uint key = HASH(b->blockno);
  acquire(&bcache.bucket_locks[key]);
  b->refcnt--;
  release(&bcache.bucket_locks[key]);
}


