#ifndef TAINT_TRANSPORT_H
#define TAINT_TRANSPORT_H

#include "config.h"
#include "ring_buf/ring_buf.h"

#ifdef __KERNEL__
#include "taint/taint_label.h"
#include <linux/errno.h>
#include <linux/export.h>
#include <linux/futex.h>
#include <linux/spinlock.h>
#include <linux/syscalls.h>
#include <linux/types.h>

#if RFVD_TAINT_DEBUG == 1
#define KT_TRANSPORT_INFO(fmt, ...) printk(KERN_INFO "[KT_TRANSPORT] " fmt, ##__VA_ARGS__)
#define KT_TRANSPORT_ERR(fmt, ...) printk(KERN_INFO "[KT_TRANSPORT] ERROR " fmt, ##__VA_ARGS__)
#else
#define KT_TRANSPORT_INFO(fmt, ...) do {} while(0)
#define KT_TRANSPORT_ERR(fmt, ...) do {} while(0)
#endif

/* 声明外部函数 */
extern int kerneltracker_shm_read(int region_id, void *buffer, size_t offset, size_t count);
extern int kerneltracker_shm_write(int region_id, const void *buffer, size_t offset, size_t count);
extern int kerneltracker_shm_allocate(size_t size, int region_id);
extern int kerneltracker_shm_get_phys_addr(int region_id, phys_addr_t *phys_addr);
extern int kerneltracker_shm_get_size(int region_id, size_t *size);
extern int kerneltracker_read_ring_buf(int region_id, _kerneltracker_ring_buf_item **item);
extern int kerneltracker_write_ring_buf(int region_id, _kerneltracker_ring_buf_item *item);

#else
#include <errno.h>
#include <fcntl.h>
#include <ring_buf/ring_buf.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#if RFVD_TAINT_DEBUG == 1
#define KT_TRANSPORT_INFO(fmt, ...) printf("[KT_TRANSPORT] " fmt, ##__VA_ARGS__)
#define KT_TRANSPORT_ERR(fmt, ...) printf("[KT_TRANSPORT] ERROR " fmt, ##__VA_ARGS__)
#else
#define KT_TRANSPORT_INFO(fmt, ...) do {} while(0)
#define KT_TRANSPORT_ERR(fmt, ...) do {} while(0)
#endif
static _kerneltracker_ring_buf *KT_RINGS[MAX_SHARED_MEMORY_REGIONS] = {NULL};

typedef uint64_t u64;
typedef uint8_t u8;
typedef uint32_t u32;

int taint_transport_init_ring_buf(int region_id, int fd);
int taint_transport_init_ring_buf_from_env(int region_id);
int taint_transport_init_ring_buf_from_path(char* shm_path, int region_id);

#endif


// =====================================
//    IO Info Ring Buffer 相关定义
// =====================================
#define IO_INFO_RING_BUF_SIZE 8 * 1024 * 1024
#define IO_INFO_RING_REGION_ID 0
#define IO_INFO_MSG_SIZE 3 * sizeof(u64)

#ifdef __KERNEL__
int taint_transport_init_io_info_ring_buf(void);
int taint_transport_get_io_info(u64 *bar_id, u64 *io_addr, u64 *times);
int taint_transport_clear_io_info_ring_buf(void);
#else
int taint_transport_init_io_info_ring_buf_from_path(char* shm_path);
int taint_transport_init_io_info_ring_buf_from_env(void);
int taint_transport_set_io_info(u64 bar_id, u64 io_addr, u64 times);
int taint_transport_clear_io_info_ring_buf(void);
#endif

// =====================================
//    Taint Info Ring Buffer 相关定义
// =====================================
#define TAINT_INFO_RING_BUF_SIZE 8 * 1024 * 1024
#define TAINT_INFO_RING_REGION_ID 1


#ifdef __KERNEL__
int taint_transport_init_taint_info_ring_buf(void);
int taint_transport_set_taint_info_integer_cmp(TaintTable *taint_table, u64 left_operand, u64 right_operand,
                                               u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid,
                                               char *module_name, char *func_name, u32 row, u32 col, u64 pd);
int taint_transport_set_taint_info_integer_cmp_fast(TaintTable *taint_table, u64 left_operand, u64 right_operand,
                                                    u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid, u64 pd);

int taint_transport_set_taint_info_float_cmp(TaintTable *taint_table, double left_operand, double right_operand,
                                             u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid,
                                             char *module_name, char *func_name, u32 row, u32 col, u64 pd);
int taint_transport_set_taint_info_float_cmp_fast(TaintTable *taint_table, double left_operand, double right_operand,
                                                  u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid, u64 pd);

#else
int taint_transport_init_taint_info_ring_buf_from_path(char* shm_path);
int taint_transport_init_taint_info_ring_buf_from_env(void);
int taint_transport_get_taint_info(u8 **buf);
#endif

#endif
