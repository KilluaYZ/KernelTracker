#ifndef _RING_BUF_H_
#define _RING_BUF_H_

/* 环形缓冲区，提供内核态和用户态统一的接口 */

#include "config.h"

#ifdef __KERNEL__
#include <linux/errno.h>
#include <linux/futex.h>
#include <linux/spinlock.h>
#include <linux/syscalls.h>
#include <linux/types.h>
#if RFVD_TAINT_DEBUG == 1
#define KT_RING_INFO(fmt, ...) printk(KERN_INFO "[KT_RING] " fmt, ##__VA_ARGS__)
#define KT_RING_ERR(fmt, ...) printk(KERN_INFO "[KT_RING] ERROR " fmt, ##__VA_ARGS__)
#else
#define KT_RING_INFO(fmt, ...) do {} while(0)
#define KT_RING_ERR(fmt, ...) do {} while(0)
#endif

#else
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/syscall.h>
#include <unistd.h>
#define ERESTARTSYS 512
#define ERESTARTNOINTR 513
#define ERESTARTNOHAND 514        /* restart if no handler.. */
#define ENOIOCTLCMD 515           /* No ioctl command */
#define ERESTART_RESTARTBLOCK 516 /* restart by calling sys_restart_syscall */
#define EPROBE_DEFER 517          /* Driver requests probe retry */
#define EOPENSTALE 518            /* open found a stale dentry */
#define ENOPARAM 519              /* Parameter not supported */

/* Defined for the NFSv3 protocol */
#define EBADHANDLE 521            /* Illegal NFS file handle */
#define ENOTSYNC 522              /* Update synchronization mismatch */
#define EBADCOOKIE 523            /* Cookie is stale */
#define ENOTSUPP 524              /* Operation is not supported */
#define ETOOSMALL 525             /* Buffer or request is too small */
#define ESERVERFAULT 526          /* An untranslatable error occurred */
#define EBADTYPE 527              /* Type not supported by server */
#define EJUKEBOX 528              /* Request initiated, but will not complete before timeout */
#define EIOCBQUEUED 529           /* iocb queued, will get completion event */
#define ERECALLCONFLICT 530       /* conflict with recalled state */
#define ENOGRACE 531              /* NFS file lock reclaim refused */
#define MAX_SHARED_MEMORY_REGIONS 4

#if RFVD_TAINT_DEBUG == 1
#define KT_RING_INFO(fmt, ...) printf("[KT_RING] " fmt, ##__VA_ARGS__)
#define KT_RING_ERR(fmt, ...) printf("[KT_RING] ERROR " fmt, ##__VA_ARGS__)
#else
#define KT_RING_INFO(fmt, ...) do {} while(0)
#define KT_RING_ERR(fmt, ...) do {} while(0)
#endif
/*精简的共享内存区域元信息头*/
#define CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC 0x56495348 /* "VISH" */
struct concise_shared_memory_region_info {
  int region_id;         /* 区域ID */
  uint32_t offset;       /* 偏移 */
  size_t size;           /* 大小 */
  uint32_t is_allocated; /* 是否已分配 */
};
struct concise_shared_memory_region_header {
  uint32_t magic;
  int futex_lock; // 简化为普通int，避免C11扩展
  struct concise_shared_memory_region_info regions[MAX_SHARED_MEMORY_REGIONS];
};

// 为了兼容性，定义region_header为concise_shared_memory_region_header的别名
typedef struct concise_shared_memory_region_header region_header;

int region_header_acquire_lock(struct concise_shared_memory_region_header *header);
int region_header_release_lock(struct concise_shared_memory_region_header *header);

#endif

/*环形缓冲区*/

typedef struct _kerneltracker_ring_buf_item {
  size_t length; // 消息字节数
} _kerneltracker_ring_buf_item;

typedef struct _kerneltracker_ring_buf {
  size_t r_offset;            // 读指针偏移
  size_t w_offset;            // 写指针偏移
  size_t length;              // 缓冲区长度
  size_t free_length;         // 空闲长度
  size_t item_cnt;            // item 数量
#ifdef __KERNEL__
  atomic_t futex_item_cnt;    // item 数量 (内核态)
  atomic_t futex_lock;        // Futex 锁，0=未锁定, 1=已锁定 (内核态)
#else
  _Atomic int futex_item_cnt; // item 数量 (用户态)
  _Atomic int futex_lock;     // Futex 锁，0=未锁定, 1=已锁定 (用户态)
#endif
} _kerneltracker_ring_buf;

int _kerneltracker_ring_buf_init(_kerneltracker_ring_buf **ring, void *base, size_t length);
int _kerneltracker_ring_buf_free(_kerneltracker_ring_buf **ring);

int _kerneltracker_ring_buf_item_init(_kerneltracker_ring_buf_item **item, size_t length);
int _kerneltracker_ring_buf_item_free(_kerneltracker_ring_buf_item **item);

int _kerneltracker_ring_buf_push(_kerneltracker_ring_buf *ring, _kerneltracker_ring_buf_item *item);
int _kerneltracker_ring_buf_pop(_kerneltracker_ring_buf *ring, _kerneltracker_ring_buf_item **item);
int _kerneltracker_ring_buf_is_empty(_kerneltracker_ring_buf *ring);
int _kerneltracker_ring_buf_is_full(_kerneltracker_ring_buf *ring);
int _kerneltracker_ring_buf_size(_kerneltracker_ring_buf *ring);
int _kerneltracker_ring_buf_capacity(_kerneltracker_ring_buf *ring);
int _kerneltracker_ring_buf_clear(_kerneltracker_ring_buf *ring);

void _kerneltracker_item_cnt_atomic_inc(_kerneltracker_ring_buf *ring);
void _kerneltracker_item_cnt_atomic_dec(_kerneltracker_ring_buf *ring);
size_t _kerneltracker_item_cnt_atomic_read(_kerneltracker_ring_buf *ring);
void _kerneltracker_item_cnt_atomic_write(_kerneltracker_ring_buf *ring, size_t value);

void _kerneltracker_acquire_lock(_kerneltracker_ring_buf *ring);
void _kerneltracker_release_lock(_kerneltracker_ring_buf *ring);

// 辅助函数
void *_kerneltracker_malloc(size_t size);
void _kerneltracker_free(void *ptr);
size_t wr_offset_move_forward(size_t length, size_t offset, size_t step);
_kerneltracker_ring_buf_item *_kerneltracker_get_item_ptr(void *base, size_t length, size_t offset);
int ring_r_offset_move_next(_kerneltracker_ring_buf *ring);
int ring_w_offset_move_next(_kerneltracker_ring_buf *ring);
// Futex 相关函数（内部使用，不需要在头文件中声明）

#endif
