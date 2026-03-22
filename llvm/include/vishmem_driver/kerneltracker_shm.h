#ifndef KERNELTRACKER_SHM_H
#define KERNELTRACKER_SHM_H

#include <linux/types.h>

/* 共享内存操作接口 */
int kerneltracker_shm_read(int region_id, void *buffer, size_t offset, size_t count);
int kerneltracker_shm_write(int region_id, const void *buffer, size_t offset, size_t count);
int kerneltracker_shm_allocate(size_t size, int *region_id);
int kerneltracker_shm_get_phys_addr(int region_id, phys_addr_t *phys_addr);
int kerneltracker_shm_get_size(int region_id, size_t *size);

#endif /* KERNELTRACKER_SHM_H */
