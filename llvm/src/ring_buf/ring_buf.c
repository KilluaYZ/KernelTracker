#include "ring_buf/ring_buf.h"

#ifdef __KERNEL__
#include <linux/atomic.h>
#include <linux/futex.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/syscalls.h>
#include <linux/types.h>
#include <linux/vmalloc.h>
#include <linux/xarray.h>

#else

#include <linux/futex.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

// 声明 syscall 函数
long syscall(long number, ...);
#endif

// 内核模块元信息
#ifdef __KERNEL__
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("KernelTracker Ring Buffer Module");
MODULE_AUTHOR("KernelTracker Team");
MODULE_VERSION("1.0");
#endif

void *_kerneltracker_malloc(size_t size) {
#ifdef __KERNEL__
  return kmalloc(size, GFP_KERNEL);
#else
  return malloc(size);
#endif
}

void _kerneltracker_free(void *ptr) {
#ifdef __KERNEL__
  kfree(ptr);
#else
  free(ptr);
#endif
}

// 前向声明
#ifdef __KERNEL__
int _kerneltracker_futex_acquire_lock(atomic_t *futex);
void _kerneltracker_futex_release_lock(atomic_t *futex);
#else
int _kerneltracker_futex_acquire_lock(_Atomic int *futex);
void _kerneltracker_futex_release_lock(_Atomic int *futex);
#endif

void _kerneltracker_item_cnt_atomic_inc(_kerneltracker_ring_buf *ring) {
  // 使用futex锁保护原子操作，确保跨OS同步
  _kerneltracker_futex_acquire_lock(&ring->futex_item_cnt);
  ring->item_cnt++;
  _kerneltracker_futex_release_lock(&ring->futex_item_cnt);
}

void _kerneltracker_item_cnt_atomic_dec(_kerneltracker_ring_buf *ring) {
  // 使用futex锁保护原子操作，确保跨OS同步
  _kerneltracker_futex_acquire_lock(&ring->futex_item_cnt);
  ring->item_cnt--;
  _kerneltracker_futex_release_lock(&ring->futex_item_cnt);
}

size_t _kerneltracker_item_cnt_atomic_read(_kerneltracker_ring_buf *ring) {
  // 使用futex锁保护原子操作，确保跨OS同步
  _kerneltracker_futex_acquire_lock(&ring->futex_item_cnt);
  size_t result = ring->item_cnt;
  _kerneltracker_futex_release_lock(&ring->futex_item_cnt);
  return result;
}

void _kerneltracker_item_cnt_atomic_write(_kerneltracker_ring_buf *ring, size_t value) {
  // 使用futex锁保护原子操作，确保跨OS同步
  _kerneltracker_futex_acquire_lock(&ring->futex_item_cnt);
  ring->item_cnt = value;
  _kerneltracker_futex_release_lock(&ring->futex_item_cnt);
}

// 安全的内存复制函数，对于所有数据都分块复制以避免 soft lockup
// 注意：此函数在持有锁的情况下调用，不能使用 cond_resched()
static void _kerneltracker_safe_memcpy(void *dst, const void *src, size_t len) {
#ifdef __KERNEL__
  // 根据数据大小动态调整块大小
  size_t chunk_size;
  if (len > 16384) {        // > 16KB: 使用 4KB 块
    chunk_size = 4096;
  } else if (len > 4096) {  // > 4KB: 使用 1KB 块
    chunk_size = 1024;
  } else if (len > 1024) {  // > 1KB: 使用 256 字节块
    chunk_size = 256;
  } else {                  // <= 256B: 直接复制
    memcpy(dst, src, len);
    return;
  }
  
  // 分块复制
  size_t copied = 0;
  while (copied < len) {
    size_t current_chunk = (len - copied > chunk_size) ? chunk_size : (len - copied);
    memcpy((char *)dst + copied, (const char *)src + copied, current_chunk);
    copied += current_chunk;
    // 每次复制后让出 CPU，避免 soft lockup
    cpu_relax();
  }
#else
  // 用户空间直接使用 memcpy
  memcpy(dst, src, len);
#endif
}

// Futex 相关函数实现
#ifdef __KERNEL__
static int _kerneltracker_futex_wake(atomic_t *futex) {
  // 内核态中不使用 futex_wake，直接返回
  (void)futex;
  return 0;
}
#else
static int _kerneltracker_futex_wait(_Atomic int *futex, int val) { return syscall(SYS_futex, futex, FUTEX_WAIT, val, NULL, NULL, 0); }

static int _kerneltracker_futex_wake(_Atomic int *futex) { return syscall(SYS_futex, futex, FUTEX_WAKE, 1, NULL, NULL, 0); }
#endif

#ifdef __KERNEL__
int _kerneltracker_futex_acquire_lock(atomic_t *futex) {
  int retry = 1000000; // 最大重试次数

  while (retry--) {
    // 尝试原子地获取锁
    if (cmpxchg((int *)futex, 0, 1) == 0) {
      smp_mb(); // 内存屏障
      return 0; // 成功获取锁
    }

    // 如果获取锁失败，使用忙等待，但给内层等待设置上限避免无限等待
    int inner_retry = 1000;
    while (atomic_read(futex) != 0 && inner_retry > 0) {
      cpu_relax(); // 内核态让出 CPU
      inner_retry--;
      
      // 检查锁是否已释放
      if (atomic_read(futex) == 0) {
        break; // 锁已释放，退出内层循环，继续外层重试
      }
    }

    // 如果内层循环超时但锁仍被持有，继续外层重试（而不是直接返回）
    // 这样可以避免在锁竞争激烈时立即失败
  }

  return -1; // 超时
}
#else
int _kerneltracker_futex_acquire_lock(_Atomic int *futex) {
  int retry = 1000000; // 最大重试次数

  while (retry--) {
    // 尝试原子地获取锁
    int expected = 0;
    if (atomic_compare_exchange_weak(futex, &expected, 1)) {
      atomic_thread_fence(memory_order_acquire);
      return 0; // 成功获取锁
    }

    // 如果获取锁失败，使用futex等待
    int current_val = atomic_load(futex);
    if (current_val != 0) {
      _kerneltracker_futex_wait(futex, current_val);
    }
  }

  return -1; // 超时
}
#endif

#ifdef __KERNEL__
void _kerneltracker_futex_release_lock(atomic_t *futex) {
  smp_mb(); // 内存屏障
  atomic_set(futex, 0);

  // 唤醒等待的线程
  _kerneltracker_futex_wake(futex);
}
#else
void _kerneltracker_futex_release_lock(_Atomic int *futex) {
  atomic_thread_fence(memory_order_release);
  atomic_store(futex, 0);

  // 唤醒等待的线程
  _kerneltracker_futex_wake(futex);
}
#endif

void _kerneltracker_acquire_lock(_kerneltracker_ring_buf *ring) {
  if (_kerneltracker_futex_acquire_lock(&ring->futex_lock) < 0) {
    KT_RING_ERR("acquire_lock: failed to acquire futex lock\n");
  }
}

void _kerneltracker_release_lock(_kerneltracker_ring_buf *ring) { _kerneltracker_futex_release_lock(&ring->futex_lock); }

#ifndef __KERNEL__

int region_header_acquire_lock(struct concise_shared_memory_region_header *header) {
  int retry = 1000000; // 最大重试次数

  while (retry--) {
    // 尝试原子地获取锁 - 使用简单的比较和交换
    if (__sync_bool_compare_and_swap(&header->futex_lock, 0, 1)) {
      __sync_synchronize(); // 内存屏障
      return 0;             // 成功获取锁
    }

    // 如果获取锁失败，等待锁被释放
    while (header->futex_lock != 0) {
      sched_yield(); // 用户态让出 CPU

      // 尝试 futex 等待
      if (header->futex_lock == 1) {
        syscall(SYS_futex, &header->futex_lock, FUTEX_WAIT, 1, NULL, NULL, 0);
      }
    }
  }

  return -1; // 超时
}

int region_header_release_lock(struct concise_shared_memory_region_header *header) {
  __sync_synchronize(); // 内存屏障
  header->futex_lock = 0;

  // 唤醒等待的线程
  syscall(SYS_futex, &header->futex_lock, FUTEX_WAKE, 1, NULL, NULL, 0);

  return 0;
}

#endif

int _kerneltracker_ring_buf_is_empty(_kerneltracker_ring_buf *ring) {
  if (!ring) {
    KT_RING_ERR("ring_buf_is_empty: ring is null\n");
    return -EINVAL;
  }
  return _kerneltracker_item_cnt_atomic_read(ring) == 0;
}

int _kerneltracker_ring_buf_is_full(_kerneltracker_ring_buf *ring) {
  if (!ring) {
    KT_RING_ERR("ring_buf_is_full: ring is null\n");
    return -EINVAL;
  }
  return _kerneltracker_item_cnt_atomic_read(ring) > 0 && ring->r_offset == ring->w_offset;
}

int _kerneltracker_ring_buf_size(_kerneltracker_ring_buf *ring) {
  if (!ring) {
    KT_RING_ERR("ring_buf_size: ring is null\n");
    return -EINVAL;
  }
  return _kerneltracker_item_cnt_atomic_read(ring);
}

int _kerneltracker_ring_buf_init(_kerneltracker_ring_buf **ring, void *base, size_t length) {
  if (!ring || !base || length <= 0) {
    KT_RING_ERR("ring_buf_init: ring, base or length is null\n");
    return -EINVAL;
  }

  if (length < sizeof(_kerneltracker_ring_buf)) {
    KT_RING_ERR("ring_buf_init: length is too small\n");
    return -EINVAL;
  }

  // 将ring header放在base地址上
  (*ring) = (_kerneltracker_ring_buf *)base;

  // 数据区域从header之后开始
  size_t header_size = sizeof(_kerneltracker_ring_buf);
  size_t data_length = length - header_size;

  // 初始化ring buffer结构
  (*ring)->r_offset = 0;
  (*ring)->w_offset = 0;
  (*ring)->length = data_length; // 数据区域长度
  (*ring)->free_length = data_length;
  (*ring)->item_cnt = 0;

#ifdef __KERNEL__
  atomic_set(&(*ring)->futex_item_cnt, 0);
  atomic_set(&(*ring)->futex_lock, 0);
#else
  atomic_init(&(*ring)->futex_item_cnt, 0);
  atomic_init(&(*ring)->futex_lock, 0);
#endif

  KT_RING_INFO("ring_buf_init: ring_buf init success base = %p, length = %zu, data_length = %zu\n", base, length, data_length);
  return 0;
}

int _kerneltracker_ring_buf_item_init(_kerneltracker_ring_buf_item **item, size_t length) {
  if (!item || length <= 0) {
    KT_RING_ERR("ring_buf_item_init: item or length is null\n");
    return -EINVAL;
  }

  *item = (_kerneltracker_ring_buf_item *)_kerneltracker_malloc(sizeof(_kerneltracker_ring_buf_item) + length);
  if (!*item) {
    KT_RING_ERR("ring_buf_item_init: malloc failed\n");
    return -ENOMEM;
  }
  (*item)->length = length;
  return 0;
}

int _kerneltracker_ring_buf_free(_kerneltracker_ring_buf **ring) {
  if (!ring || !*ring) {
    KT_RING_ERR("_kerneltracker_ring_buf_free: ring is null\n");
    return -EINVAL;
  }
  *ring = (void *)NULL;
  return 0;
}

int _kerneltracker_ring_buf_item_free(_kerneltracker_ring_buf_item **item) {
  if (!item || !*item) {
    KT_RING_ERR("ring_buf_item_free: item is null\n");
    return -EINVAL;
  }
  _kerneltracker_free(*item);
  *item = (void *)NULL;
  return 0;
}

size_t wr_offset_move_forward(size_t length, size_t offset, size_t step) {
  if (length <= 0 || step < 0) {
    KT_RING_ERR("wr_offset_move_forward: length, offset or step is 0\n");
    return offset;
  }

  size_t new_offset = offset + step;
  if (new_offset < offset) {
    KT_RING_ERR("wr_offset_move_forward: offset + step is overflow! offset = %zu, step = %zu\n", offset, step);
    return offset;
  }

  if (new_offset >= length) {
    new_offset = new_offset % length;
  }

  return new_offset;
}

_kerneltracker_ring_buf_item *_kerneltracker_get_item_ptr(void *base, size_t length, size_t offset) {
  if (!base) {
    KT_RING_ERR("_kerneltracker_get_item_ptr: base is null\n");
    return NULL;
  }
  if (length == 0) {
    KT_RING_ERR("_kerneltracker_get_item_ptr: length is 0\n");
    return NULL;
  }
  if (offset >= length) {
    KT_RING_ERR("_kerneltracker_get_item_ptr: offset is greater than length, offset=%zu, length=%zu\n", offset, length);
    return NULL;
  }

  // 确保指针计算安全
  void *ptr = (char *)base + offset;
  return (_kerneltracker_ring_buf_item *)ptr;
}

int ring_r_offset_move_next(_kerneltracker_ring_buf *ring) {
  if (!ring) {
    KT_RING_ERR("ring_r_offset_move_next: ring is null\n");
    return -EINVAL;
  }

  // 检查环形缓冲区状态
  if (ring->length == 0) {
    KT_RING_ERR("ring_r_offset_move_next: ring->length is 0, ring may be corrupted\n");
    return -EINVAL;
  }

  // 计算数据区域的基地址（跳过ring header）
  void *data_base = (char *)ring + sizeof(_kerneltracker_ring_buf);
  _kerneltracker_ring_buf_item *item = _kerneltracker_get_item_ptr(data_base, ring->length, ring->r_offset);
  if (!item) {
    KT_RING_ERR("ring_r_offset_move_next: get_item_ptr failed\n");
    return -EINVAL;
  }
  size_t item_length = item->length + sizeof(_kerneltracker_ring_buf_item);
  size_t new_offset = wr_offset_move_forward(ring->length, ring->r_offset, item_length);
  if (new_offset == ring->r_offset) {
    KT_RING_ERR("ring_r_offset_move_next: wr_offset_move_forward failed\n");
    return -ENOSPC;
  }
  ring->r_offset = new_offset;
  return 0;
}

int ring_w_offset_move_next(_kerneltracker_ring_buf *ring) {
  if (!ring) {
    KT_RING_ERR("ring_w_offset_move_next: ring is null\n");
    return -EINVAL;
  }

  // 检查环形缓冲区状态
  if (ring->length == 0) {
    KT_RING_ERR("ring_w_offset_move_next: ring->length is 0, ring may be corrupted\n");
    return -EINVAL;
  }

  // 计算数据区域的基地址（跳过ring header）
  void *data_base = (char *)ring + sizeof(_kerneltracker_ring_buf);
  _kerneltracker_ring_buf_item *item = _kerneltracker_get_item_ptr(data_base, ring->length, ring->w_offset);
  if (!item) {
    KT_RING_ERR("ring_w_offset_move_next: get_item_ptr failed\n");
    return -EINVAL;
  }
  size_t item_length = item->length + sizeof(_kerneltracker_ring_buf_item);
  size_t new_offset = wr_offset_move_forward(ring->length, ring->w_offset, item_length);
  if (new_offset == ring->w_offset) {
    KT_RING_ERR("ring_w_offset_move_next: wr_offset_move_forward failed\n");
    return -ENOSPC;
  }
  ring->w_offset = new_offset;
  return 0;
}

int _kerneltracker_ring_buf_push(_kerneltracker_ring_buf *ring, _kerneltracker_ring_buf_item *item) {

  if (!ring || !item) {
    KT_RING_ERR("_kerneltracker_ring_buf_push: ring or item is null\n");
    return -EINVAL;
  }

  int ret = 0;
  // 为防止free_length被修改，此处需要先上锁
  _kerneltracker_acquire_lock(ring);

  size_t item_length = item->length + sizeof(_kerneltracker_ring_buf_item);

  // 检查环形缓冲区状态
  if (ring->length == 0) {
    KT_RING_ERR("_kerneltracker_ring_buf_push: ring->length is 0, ring may be corrupted\n");
    ret = -EINVAL;
    goto out;
  }

  // 检查是否有足够空间
  if (item_length > ring->free_length) {
    KT_RING_ERR("_kerneltracker_ring_buf_push: not enough space, need %zu, available %zu\n", item_length, ring->free_length);
    ret = -ENOSPC;
    goto out;
  }

  // 计算数据区域的基地址（跳过ring header）
  void *data_base = (void *)((char *)ring + sizeof(_kerneltracker_ring_buf));
  _kerneltracker_ring_buf_item *wptr = _kerneltracker_get_item_ptr(data_base, ring->length, ring->w_offset);

  if (!wptr) {
    KT_RING_ERR("_kerneltracker_ring_buf_push: get_item_ptr failed\n");
    ret = -EINVAL;
    goto out;
  }

  // 此时，我们默认 wptr 已经在正确的位置上，面前就是一片空闲空间
  // 因此，我们只需要将 item 复制到 wptr 的位置即可
  // 这里我们做一个优化
  if (ring->w_offset + item_length <= ring->length) {
    // 如果wptr + 写入长度 <= buffer 的长度就使用memcpy（不需要wrap）
    _kerneltracker_safe_memcpy(wptr, item, item_length);
  } else {
    // 如果会超过，则进行 wrap，分两段复制以提高性能
    char *src = (char *)item;
    // 计算第一部分的大小（从 w_offset 到 ring->length 的剩余空间）
    size_t first_part_size = ring->length - ring->w_offset;
    // 计算第二部分的大小（需要从 0 开始的部分）
    size_t second_part_size = item_length - first_part_size;
    
    // 边界检查
    if (first_part_size > item_length || second_part_size > item_length) {
      KT_RING_ERR("_kerneltracker_ring_buf_push: invalid part size, first=%zu, second=%zu, total=%zu\n",
                  first_part_size, second_part_size, item_length);
      ret = -EINVAL;
      goto out;
    }
    
    // 复制第一部分：从 w_offset 到 ring->length
    char *first_dst = (char *)wptr;
    _kerneltracker_safe_memcpy(first_dst, src, first_part_size);
    
    // 复制第二部分：从 0 开始
    char *second_dst = (char *)data_base;
    _kerneltracker_safe_memcpy(second_dst, src + first_part_size, second_part_size);
  }

  if ((ret = ring_w_offset_move_next(ring)) < 0) {
    KT_RING_ERR("_kerneltracker_ring_buf_push: ring_w_offset_move_next failed -> ret = %d\n", ret);
    ret = -ENOSPC;
    goto out;
  }
  // 增加存入的对象数量
  _kerneltracker_item_cnt_atomic_inc(ring);
  // 更新空闲长度
  ring->free_length -= item_length;
out:
  _kerneltracker_release_lock(ring);
  return ret;
}

int _kerneltracker_ring_buf_pop(_kerneltracker_ring_buf *ring, _kerneltracker_ring_buf_item **item) {
  if (!ring || !item) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: ring or item is null\n");
    return -EINVAL;
  }

  // 先检查一下是否可以读缓存（缓存非空）
  if (_kerneltracker_ring_buf_is_empty(ring)) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: ring is empty\n");
    return -ENODATA;
  }

  int ret = 0;

  // 检查环形缓冲区状态
  if (ring->length == 0) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: ring->length is 0, ring may be corrupted\n");
    return -EINVAL;
  }

  // 验证 r_offset 的有效性，防止读取到错误位置
  if (ring->r_offset >= ring->length) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: invalid r_offset %zu (ring->length: %zu)\n", 
                ring->r_offset, ring->length);
    return -EINVAL;
  }

  // 计算数据区域的基地址（跳过ring header）
  void *data_base = (void *)((char *)ring + sizeof(_kerneltracker_ring_buf));
  _kerneltracker_ring_buf_item *rptr = _kerneltracker_get_item_ptr(data_base, ring->length, ring->r_offset);
  if (!rptr) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: get_item_ptr failed\n");
    return -EINVAL;
  }
  
  // 先获取锁，确保读取数据的一致性（避免并发写入导致读取到损坏的数据）
  _kerneltracker_acquire_lock(ring);
  
  // 在持有锁的情况下，重新验证 r_offset（可能已经被其他线程修改）
  if (ring->r_offset >= ring->length) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: r_offset changed during lock acquisition %zu (ring->length: %zu)\n", 
                ring->r_offset, ring->length);
    ret = -EINVAL;
    goto out;
  }
  
  // 重新获取 rptr（因为 r_offset 可能已经改变）
  rptr = _kerneltracker_get_item_ptr(data_base, ring->length, ring->r_offset);
  if (!rptr) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: get_item_ptr failed after lock\n");
    ret = -EINVAL;
    goto out;
  }
  
  // 添加读内存屏障，确保读取到最新的数据
#ifdef __KERNEL__
  rmb(); // 读内存屏障（内核态）
#else
  atomic_thread_fence(memory_order_acquire); // 读内存屏障（用户态）
#endif
  
  // 验证 rptr->length 的有效性，防止访问无效内存导致 SIGBUS
  // length 不能超过 ring buffer 的数据区域大小
  // 同时需要确保 item_length 不会导致溢出
  size_t max_valid_length = ring->length - sizeof(_kerneltracker_ring_buf_item);
  
  // 添加额外的诊断信息：检查 rptr 指向的内存是否看起来像有效的 item header
  // 如果 length 异常大（比如超过 ring->length），可能是内存损坏或读取到了错误位置
  if (rptr->length > max_valid_length || rptr->length == 0) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: invalid item length %zu (max valid: %zu, ring->length: %zu, r_offset: %zu, w_offset: %zu, item_cnt: %zu)\n", 
                rptr->length, max_valid_length, ring->length, ring->r_offset, ring->w_offset, ring->item_cnt);
    
    // 如果 r_offset 和 w_offset 相同，说明 buffer 是空的，不应该尝试读取
    if (ring->r_offset == ring->w_offset) {
      KT_RING_ERR("_kerneltracker_ring_buf_pop: r_offset == w_offset but item_cnt != 0, ring buffer state inconsistent\n");
      // 尝试修复：重置 item_cnt
      _kerneltracker_item_cnt_atomic_write(ring, 0);
      ret = -ENODATA;
      goto out;
    }
    
    // 如果 r_offset 指向了明显错误的位置，尝试跳过这个位置
    // 但只跳过最小 item 大小，避免跳过太多数据
    size_t min_item_size = sizeof(_kerneltracker_ring_buf_item);
    if (ring->r_offset + min_item_size < ring->length) {
      KT_RING_ERR("_kerneltracker_ring_buf_pop: attempting to skip corrupted item at r_offset %zu\n", ring->r_offset);
      ring->r_offset = (ring->r_offset + min_item_size) % ring->length;
      // 减少 item_cnt，因为跳过了这个 item
      if (ring->item_cnt > 0) {
        _kerneltracker_item_cnt_atomic_dec(ring);
      }
      ret = -EAGAIN; // 返回 EAGAIN 表示应该重试
      goto out;
    }
    
    ret = -EINVAL;
    goto out;
  }
  
  size_t item_length = rptr->length + sizeof(_kerneltracker_ring_buf_item);
  
  // 再次验证 item_length 不会导致溢出
  if (item_length < rptr->length || item_length > ring->length) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: item_length overflow or too large: %zu (ring->length: %zu)\n", 
                item_length, ring->length);
    ret = -EINVAL;
    goto out;
  }

  // 确定非空，可以开始读缓存
  // 首先申请一片空间，注意这里只需要数据长度，不包括item header
  if ((ret = _kerneltracker_ring_buf_item_init(item, rptr->length)) < 0) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: _kerneltracker_ring_buf_item_init failed -> ret = %d\n", ret);
    goto out;
  }
  if (ring->r_offset + item_length <= ring->length) {
    // 直接复制整个item（包括header和数据，不需要wrap）
    _kerneltracker_safe_memcpy((*item), rptr, item_length);
  } else {
    // 如果会超过，则进行 wrap，分两段复制以提高性能
    char *dst = (char *)(*item);
    // 计算第一部分的大小（从 r_offset 到 ring->length 的剩余空间）
    size_t first_part_size = ring->length - ring->r_offset;
    // 计算第二部分的大小（需要从 0 开始的部分）
    size_t second_part_size = item_length - first_part_size;
    
    // 边界检查
    if (first_part_size > item_length || second_part_size > item_length) {
      KT_RING_ERR("_kerneltracker_ring_buf_pop: invalid part size, first=%zu, second=%zu, total=%zu\n",
                  first_part_size, second_part_size, item_length);
      ret = -EINVAL;
      goto out;
    }
    
    // 复制第一部分：从 r_offset 到 ring->length
    char *first_src = (char *)rptr;
    _kerneltracker_safe_memcpy(dst, first_src, first_part_size);
    
    // 复制第二部分：从 0 开始
    char *second_src = (char *)data_base;
    _kerneltracker_safe_memcpy(dst + first_part_size, second_src, second_part_size);
  }
  if ((ret = ring_r_offset_move_next(ring)) < 0) {
    KT_RING_ERR("_kerneltracker_ring_buf_pop: ring_r_offset_move_next failed -> ret = %d\n", ret);
    ret = -ENOSPC;
    goto out;
  }
  _kerneltracker_item_cnt_atomic_dec(ring);
  // 更新空闲长度
  ring->free_length += sizeof(_kerneltracker_ring_buf_item) + (*item)->length;
out:
  _kerneltracker_release_lock(ring);
  return ret;
}

int _kerneltracker_ring_buf_capacity(_kerneltracker_ring_buf *ring) {
  if (!ring) {
    KT_RING_ERR("ring_buf_capacity: ring is null\n");
    return -EINVAL;
  }
  return ring->length;
}

int _kerneltracker_ring_buf_clear(_kerneltracker_ring_buf *ring) {
  if (!ring) {
    KT_RING_ERR("_kerneltracker_ring_buf_clear: ring is null\n");
    return -EINVAL;
  }
  _kerneltracker_acquire_lock(ring);
  ring->r_offset = 0;
  ring->w_offset = 0;
  _kerneltracker_item_cnt_atomic_write(ring, 0);
  _kerneltracker_release_lock(ring);
  return 0;
}
