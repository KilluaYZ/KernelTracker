// SPDX-License-Identifier: GPL-2.0
/* uio_pci_kerneltracker - KernelTracker UIO driver for PCI 2.3 devices
 *
 * Copyright (C) 2025 RFuzzer.
 * Author: ZiYang <2959243019@qq.com>
 *
 * Since the driver does not declare any device ids, you must allocate
 * id and bind the device to the driver yourself.  For example:
 *
 * # echo "8086 10f5" > /sys/bus/pci/drivers/uio_pci_kerneltracker_driver/new_id
 * # echo -n 0000:00:19.0 > /sys/bus/pci/drivers/e1000e/unbind
 * # echo -n 0000:00:19.0 > /sys/bus/pci/drivers/uio_pci_kerneltracker_driver/bind
 * # ls -l /sys/bus/pci/devices/0000:00:19.0/driver
 * .../0000:00:19.0/driver -> ../../../bus/pci/drivers/uio_pci_kerneltracker_driver
 *
 * Driver won't bind to devices which do not support the Interrupt Disable Bit
 * in the command register. All devices compliant to PCI 2.3 (circa 2002) and
 * all compliant PCI Express devices should support this bit.
 */

#include "ring_buf/ring_buf.h"
#include <linux/atomic.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/futex.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pci.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/types.h>
#include <linux/uio_driver.h>
#include <linux/vmalloc.h>

#include "config.h"

#define DRIVER_VERSION "0.01.0"
#define DRIVER_AUTHOR "ZiYang <2959243019@qq.com>"
#define DRIVER_DESC "KernelTracker UIO driver for PCI 2.3 devices"

/* 共享内存配置 */
#define SHARED_MEMORY_SIZE (1024 * 1024) /* 1MB 共享内存 */
#define MAX_SHARED_MEMORY_REGIONS 4

/* 共享内存区域结构 */
struct shared_memory_region {
  void *virt_addr;            /* 虚拟地址 */
  phys_addr_t phys_addr;      /* 物理地址 */
  size_t size;                /* 大小 */
  bool is_allocated;          /* 是否已分配 */
  struct mutex lock;          /* 互斥锁 */
  int bar_index;              /* 所属BAR索引 */
  resource_size_t bar_offset; /* 在BAR中的偏移 */
};

/* BAR内存区域信息 */
struct bar_memory_info {
  void *virt_addr;       /* BAR虚拟地址 */
  phys_addr_t phys_addr; /* BAR物理地址 */
  resource_size_t size;  /* BAR大小 */
  bool is_mapped;        /* 是否已映射 */
  int bar_index;         /* BAR索引 */
};

/* 全局共享内存管理器 */
struct shared_memory_manager {
  struct shared_memory_region regions[MAX_SHARED_MEMORY_REGIONS];
  struct bar_memory_info bar_info[6]; /* 最多6个BAR */
  int num_regions;
  int num_bars;
  struct mutex global_lock;
  bool is_initialized;
  struct pci_dev *pdev; /* 关联的PCI设备 */
};

/*精简的共享内存区域元信息头*/
#define CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC 0x56495348 /* "VISH" */
struct concise_shared_memory_region_info {
  int region_id;    /* 区域ID */
  u32 offset;       /* 偏移 */
  size_t size;      /* 大小 */
  u32 is_allocated; /* 是否已分配 */
};

struct concise_shared_memory_region_header {
  u32 magic;
  atomic_t futex_lock;
  struct concise_shared_memory_region_info regions[MAX_SHARED_MEMORY_REGIONS];
};

struct uio_pci_kerneltracker_dev {
  struct uio_info info;
  struct pci_dev *pdev;
  struct shared_memory_manager *shm_manager;
};

/* 全局共享内存管理器实例 */
static struct shared_memory_manager *global_shm_manager = NULL;

/* 函数声明 */
static int init_shared_memory_manager(struct shared_memory_manager *manager);
static void cleanup_shared_memory_manager(struct shared_memory_manager *manager);
static int allocate_shared_memory_region(struct shared_memory_manager *manager, size_t size, int region_id);
static int map_pci_bars(struct shared_memory_manager *manager, struct pci_dev *pdev);
static void unmap_pci_bars(struct shared_memory_manager *manager);
static int find_available_bar_space(struct shared_memory_manager *manager, size_t size, int *bar_index, resource_size_t *offset);
static void remove(struct pci_dev *pdev);

/* 导出的共享内存操作接口声明 */
int kerneltracker_shm_read(int region_id, void *buffer, size_t offset, size_t count);
int kerneltracker_shm_write(int region_id, const void *buffer, size_t offset, size_t count);
int kerneltracker_shm_allocate(size_t size, int region_id);
int kerneltracker_shm_get_phys_addr(int region_id, phys_addr_t *phys_addr);
int kerneltracker_shm_get_size(int region_id, size_t *size);
int kerneltracker_read_ring_buf(int region_id, _kerneltracker_ring_buf_item **item);
int kerneltracker_write_ring_buf(int region_id, _kerneltracker_ring_buf_item *item);

static inline struct uio_pci_kerneltracker_dev *to_uio_pci_kerneltracker_dev(struct uio_info *info) { return container_of(info, struct uio_pci_kerneltracker_dev, info); }

static int release(struct uio_info *info, struct inode *inode) {
  struct uio_pci_kerneltracker_dev *gdev = to_uio_pci_kerneltracker_dev(info);

  /*
   * This driver is insecure when used with devices doing DMA, but some
   * people (mis)use it with such devices.
   * Let's at least make sure DMA isn't left enabled after the userspace
   * driver closes the fd.
   * Note that there's a non-zero chance doing this will wedge the device
   * at least until reset.
   */
  pci_clear_master(gdev->pdev);
  return 0;
}

/* Interrupt handler. Read/modify/write the command register to disable
 * the interrupt. */
static irqreturn_t irqhandler(int irq, struct uio_info *info) {
  struct uio_pci_kerneltracker_dev *gdev = to_uio_pci_kerneltracker_dev(info);

  if (!pci_check_and_mask_intx(gdev->pdev))
    return IRQ_NONE;

  /* UIO core will signal the user process. */
  return IRQ_HANDLED;
}

static int concise_header_acquire_lock(struct concise_shared_memory_region_header *header) {
  int retry = 1000000; // 最大重试次数

  while (retry--) {
    // 尝试原子地获取锁
    if (cmpxchg(&header->futex_lock.counter, 0, 1) == 0) {
      smp_mb(); // 内存屏障
      return 0; // 成功获取锁
    }

    // 如果获取锁失败，等待锁被释放
    while (atomic_read(&header->futex_lock) != 0) {
      cpu_relax(); // 内核态让出 CPU
    }
  }

  return -EBUSY; // 超时
}

static int concise_header_release_lock(struct concise_shared_memory_region_header *header) {
  smp_mb(); // 内存屏障
  atomic_set(&header->futex_lock, 0);

  return 0;
}

static int probe(struct pci_dev *pdev, const struct pci_device_id *id) {
  struct uio_pci_kerneltracker_dev *gdev;
  struct uio_mem *uiomem;
  int err;
  int i;

  err = pcim_enable_device(pdev);
  if (err) {
    dev_err(&pdev->dev, "%s: pci_enable_device failed: %d\n", __func__, err);
    return err;
  }

  if (pdev->irq && !pci_intx_mask_supported(pdev))
    return -ENODEV;

  gdev = (struct uio_pci_kerneltracker_dev *)devm_kzalloc(&pdev->dev, sizeof(struct uio_pci_kerneltracker_dev), GFP_KERNEL);
  if (!gdev)
    return -ENOMEM;

  /* 初始化共享内存管理器 */
  if (!global_shm_manager) {
    global_shm_manager = (struct shared_memory_manager *)devm_kzalloc(&pdev->dev, sizeof(struct shared_memory_manager), GFP_KERNEL);
    if (!global_shm_manager) {
      dev_err(&pdev->dev, "Failed to allocate shared memory manager\n");
      return -ENOMEM;
    }

    err = init_shared_memory_manager(global_shm_manager);
    if (err) {
      dev_err(&pdev->dev, "Failed to initialize shared memory manager: %d\n", err);
      return err;
    }

    dev_err(&pdev->dev, "Shared memory manager initialized\n");
  }

  /* 映射PCI设备的BAR内存区域 */
  err = map_pci_bars(global_shm_manager, pdev);
  if (err) {
    dev_err(&pdev->dev, "Failed to map PCI BARs: %d\n", err);
    return err;
  }

  gdev->shm_manager = global_shm_manager;
  gdev->info.name = "uio_pci_kerneltracker";
  gdev->info.version = DRIVER_VERSION;
  gdev->info.release = release;
  gdev->pdev = pdev;
  if (pdev->irq && (pdev->irq != IRQ_NOTCONNECTED)) {
    gdev->info.irq = pdev->irq;
    gdev->info.irq_flags = IRQF_SHARED;
    gdev->info.handler = irqhandler;
  } else {
    dev_warn(&pdev->dev, "No IRQ assigned to device: "
                         "no support for interrupts?\n");
  }

  uiomem = &gdev->info.mem[0];
  for (i = 0; i < MAX_UIO_MAPS; ++i) {
    struct resource *r = &pdev->resource[i];

    if (r->flags != (IORESOURCE_SIZEALIGN | IORESOURCE_MEM))
      continue;

    if (uiomem >= &gdev->info.mem[MAX_UIO_MAPS]) {
      dev_warn(&pdev->dev, "device has more than " __stringify(MAX_UIO_MAPS) " I/O memory resources.\n");
      break;
    }

    uiomem->memtype = UIO_MEM_PHYS;
    uiomem->addr = r->start & PAGE_MASK;
    uiomem->offs = r->start & ~PAGE_MASK;
    uiomem->size = (uiomem->offs + resource_size(r) + PAGE_SIZE - 1) & PAGE_MASK;
    uiomem->name = r->name;
    ++uiomem;
  }

  while (uiomem < &gdev->info.mem[MAX_UIO_MAPS]) {
    uiomem->size = 0;
    ++uiomem;
  }

  return devm_uio_register_device(&pdev->dev, &gdev->info);
}

static void remove(struct pci_dev *pdev) {
  /* 在设备移除时清理共享内存管理器 */
  if (global_shm_manager) {
    cleanup_shared_memory_manager(global_shm_manager);
    global_shm_manager = NULL;
    pr_err("KernelTracker shared memory manager cleaned up\n");
  }
}

static struct pci_driver uio_pci_driver = {
    .name = "uio_pci_kerneltracker_driver",
    .id_table = NULL, /* only dynamic id's */
    .probe = probe,
    .remove = remove,
};

/* 共享内存管理函数 */
static int init_shared_memory_manager(struct shared_memory_manager *manager) {
  int i;

  if (!manager)
    return -EINVAL;

  mutex_init(&manager->global_lock);
  manager->num_regions = 0;
  manager->num_bars = 0;
  manager->is_initialized = false;
  manager->pdev = NULL;

  /* 初始化共享内存区域 */
  for (i = 0; i < MAX_SHARED_MEMORY_REGIONS; i++) {
    manager->regions[i].virt_addr = NULL;
    manager->regions[i].phys_addr = 0;
    manager->regions[i].size = 0;
    manager->regions[i].is_allocated = false;
    manager->regions[i].bar_index = -1;
    manager->regions[i].bar_offset = 0;
    mutex_init(&manager->regions[i].lock);
  }

  /* 初始化BAR信息 */
  for (i = 0; i < 6; i++) {
    manager->bar_info[i].virt_addr = NULL;
    manager->bar_info[i].phys_addr = 0;
    manager->bar_info[i].size = 0;
    manager->bar_info[i].is_mapped = false;
    manager->bar_info[i].bar_index = i;
  }

  manager->is_initialized = true;
  return 0;
}

static void cleanup_shared_memory_manager(struct shared_memory_manager *manager) {
  int i;

  if (!manager || !manager->is_initialized)
    return;

  mutex_lock(&manager->global_lock);

  /* 清理共享内存区域（不需要释放BAR内存，因为它们是设备资源） */
  for (i = 0; i < MAX_SHARED_MEMORY_REGIONS; i++) {
    if (manager->regions[i].is_allocated) {
      /* 只是标记为未分配，不释放BAR内存 */
      manager->regions[i].is_allocated = false;
      manager->regions[i].virt_addr = NULL;
      manager->regions[i].phys_addr = 0;
      manager->regions[i].size = 0;
      manager->regions[i].bar_index = -1;
      manager->regions[i].bar_offset = 0;
    }
    mutex_destroy(&manager->regions[i].lock);
  }

  /* 取消映射BAR内存 */
  unmap_pci_bars(manager);

  manager->is_initialized = false;
  mutex_unlock(&manager->global_lock);
  mutex_destroy(&manager->global_lock);
}

static int allocate_shared_memory_region(struct shared_memory_manager *manager, size_t size, int region_id) {
  int bar_index;
  resource_size_t bar_offset;
  void *virt_addr;
  struct bar_memory_info *bar_info;
  if (!manager) {
    pr_err("allocate_shared_memory_region: manager is null\n");
    return -EINVAL;
  }
  if (!manager->is_initialized) {
    pr_err("allocate_shared_memory_region: manager is not initialized\n");
    return -EINVAL;
  }
  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS) {
    pr_err("allocate_shared_memory_region: region_id is out of range\n");
    return -EINVAL;
  }

  int ret = 0;
  mutex_lock(&manager->global_lock);
  struct shared_memory_region *target_region = &manager->regions[region_id];
  if (target_region->is_allocated) {
    ret = -EEXIST;
    goto out;
  }

  /* 在BAR中查找可用空间 */
  if (find_available_bar_space(manager, size, &bar_index, &bar_offset) != 0) {
    ret = -ENOSPC;
    goto out;
  }

  /* 找到对应的BAR信息 */
  bar_info = NULL;
  for (int j = 0; j < manager->num_bars; j++) {
    if (manager->bar_info[j].bar_index == bar_index) {
      bar_info = &manager->bar_info[j];
      break;
    }
  }

  if (!bar_info) {
    ret = -ENODEV;
    goto out;
  }

  /* 计算虚拟地址 */
  virt_addr = (char *)bar_info->virt_addr + bar_offset;

  /* 设置区域信息 */
  target_region->virt_addr = virt_addr;
  target_region->phys_addr = bar_info->phys_addr + bar_offset;
  target_region->size = size;
  target_region->is_allocated = true;
  target_region->bar_index = bar_index;
  target_region->bar_offset = bar_offset;
  manager->num_regions++;

  struct concise_shared_memory_region_header *header = (struct concise_shared_memory_region_header *)bar_info->virt_addr;
  if (concise_header_acquire_lock(header) != 0) {
    ret = -EBUSY;
    goto out;
  }
  header->regions[region_id].region_id = region_id;
  header->regions[region_id].size = target_region->size;
  header->regions[region_id].offset = target_region->bar_offset;
  header->regions[region_id].is_allocated = target_region->is_allocated;

  // 在region上初始化ring buffer
  _kerneltracker_ring_buf *ring = NULL;
  int ring_ret = _kerneltracker_ring_buf_init(&ring, target_region->virt_addr, size);
  if (ring_ret < 0) {
    pr_err("allocate_shared_memory_region: ring buffer init failed: %d\n", ring_ret);
    ret = ring_ret;
    goto out;
  }
  #if RFVD_TAINT_DEBUG == 1
  pr_err("allocate_shared_memory_region: ring = %p ring->length = %zu\n", ring, ring->length);
  pr_err("allocate_shared_memory_region: ring->r_offset = %zu ring->w_offset = %zu\n", ring->r_offset, ring->w_offset);
  pr_err("allocate_shared_memory_region: ring->free_length = %zu ring->item_cnt = %zu\n", ring->free_length, ring->item_cnt);
  #endif
#ifdef __KERNEL__
  pr_err("allocate_shared_memory_region: ring->futex_item_cnt = %d ring->futex_lock = %d\n", 
         atomic_read(&ring->futex_item_cnt), atomic_read(&ring->futex_lock));
#else
  pr_err("allocate_shared_memory_region: ring->futex_item_cnt = %d ring->futex_lock = %d\n", 
         atomic_load(&ring->futex_item_cnt), atomic_load(&ring->futex_lock));
#endif
  concise_header_release_lock(header);

  if (manager->pdev) {
    dev_err(&manager->pdev->dev, "Allocated shared memory region %d: size=%zu, bar=%d, offset=0x%llx, virt=%p, phys=0x%llx\n", region_id, size, bar_index, (unsigned long long)bar_offset, virt_addr,
             (unsigned long long)manager->regions[region_id].phys_addr);
  }
out:
  mutex_unlock(&manager->global_lock);
  return ret;
}

/* 映射PCI设备的BAR内存区域 */
/*
BAR 的内存布局
BAR 0 (设备寄存器 - 256字节)
┌─────────────────────────────────────────────────────────────────────────────────┐
│ 0x000000 - 0x000100 (256字节)                                                    │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ 设备控制寄存器 (不用于共享内存分配)                                              │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────────────┘

BAR 2 (共享内存区域 - 16MB) 这个是与hostos 的 shm 对应的
┌─────────────────────────────────────────────────────────────────────────────────┐
│ 0x000000                                                                        │
│                                                                                 │
│ 分配1: 例如 1MB                                                                  │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ Region 0: offset=0x000000, size=0x100000, virt_addr=BAR2_virt+0x000000      │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
│                                                                                 │
│ 分配2: 例如 2MB                                                                  │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ Region 1: offset=0x100000, size=0x200000, virt_addr=BAR2_virt+0x100000      │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
│                                                                                 │
│ 分配3: 例如 4MB                                                                  │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ Region 2: offset=0x300000, size=0x400000, virt_addr=BAR2_virt+0x300000      │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
│                                                                                 │
│ 剩余空间: 9MB                                                                    │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ 0x700000 - 0x1000000 (未分配)                                                │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────────────┘
*/
static int map_pci_bars(struct shared_memory_manager *manager, struct pci_dev *pdev) {
  int i, bar_count = 0;
  resource_size_t bar_size;
  void *virt_addr;

  if (!manager || !pdev)
    return -EINVAL;

  manager->pdev = pdev;

  /* 遍历所有BAR */
  for (i = 0; i < 6; i++) {
    // 只映射BAR2
    if (i != 2)
      continue;

    struct resource *res = &pdev->resource[i];

    /* 检查是否为内存资源 */
    if (!(res->flags & IORESOURCE_MEM))
      continue;

    bar_size = resource_size(res);
    if (bar_size == 0)
      continue;

    /* 映射BAR到内核虚拟地址空间 */
    virt_addr = ioremap(res->start, bar_size);
    if (!virt_addr) {
      dev_err(&pdev->dev, "Failed to map BAR %d\n", i);
      continue;
    }

    /* 保存BAR信息 */
    size_t header_size = sizeof(struct concise_shared_memory_region_header);
    struct concise_shared_memory_region_header header = {0};
    header.magic = CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC;

    manager->bar_info[bar_count].virt_addr = virt_addr;
    manager->bar_info[bar_count].phys_addr = res->start;
    manager->bar_info[bar_count].size = bar_size;
    manager->bar_info[bar_count].is_mapped = true;
    manager->bar_info[bar_count].bar_index = i;

    // 在BAR空间的开头加入concise_header
    memcpy(virt_addr, &header, header_size);

    dev_err(&pdev->dev, "Mapped BAR %d: phys=0x%llx, size=0x%llx, virt=%p\n", i, (unsigned long long)res->start, (unsigned long long)bar_size, virt_addr);

    bar_count++;
  }

  manager->num_bars = bar_count;
  return 0;
}

/* 取消映射PCI设备的BAR内存区域 */
static void unmap_pci_bars(struct shared_memory_manager *manager) {
  int i;

  if (!manager)
    return;

  for (i = 0; i < manager->num_bars; i++) {
    if (manager->bar_info[i].is_mapped && manager->bar_info[i].virt_addr) {
      iounmap(manager->bar_info[i].virt_addr);
      manager->bar_info[i].virt_addr = NULL;
      manager->bar_info[i].is_mapped = false;
    }
  }

  manager->num_bars = 0;
}

/* 在BAR中查找可用的内存空间 */
/*
假设有一个BAR，大小为1MB，进行多次分配：
BAR 0 (1MB = 0x100000 bytes)
┌─────────────────────────────────────────────────────────────────────────────────┐
│ 0x000000                                                                        │
│                                                                                 │
│ 分配1: 256KB (0x40000)                                                           │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ Region 0: offset=0x000000, size=0x40000, virt_addr=BAR_virt+0x000000        │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
│                                                                                 │
│ 分配2: 128KB (0x20000)                                                           │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ Region 1: offset=0x40000, size=0x20000, virt_addr=BAR_virt+0x40000          │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
│                                                                                 │
│ 分配3: 512KB (0x80000)                                                           │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ Region 2: offset=0x60000, size=0x80000, virt_addr=BAR_virt+0x60000          │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
│                                                                                 │
│ 剩余空间: 128KB (0x20000)                                                        │
│ ┌─────────────────────────────────────────────────────────────────────────────┐ │
│ │ 0xE0000 - 0x100000 (未分配)                                                  │ │
│ └─────────────────────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────────────┘
*/
static int find_available_bar_space(struct shared_memory_manager *manager, size_t size, int *bar_index, resource_size_t *offset) {
  int i, j;
  resource_size_t current_offset = 0;
  bool found_space = false;

  if (!manager || !bar_index || !offset)
    return -EINVAL;

  /* 遍历所有已映射的BAR */
  for (i = 0; i < manager->num_bars; i++) {
    if (!manager->bar_info[i].is_mapped)
      continue;

    // 跳过concise_header
    current_offset = sizeof(struct concise_shared_memory_region_header);

    /* 检查该BAR中已分配的区域，找到可用空间 */
    for (j = 0; j < MAX_SHARED_MEMORY_REGIONS; j++) {
      if (!manager->regions[j].is_allocated || manager->regions[j].bar_index != manager->bar_info[i].bar_index)
        continue;

      /* 如果当前偏移在已分配区域内，跳过到区域末尾 */
      if (current_offset >= manager->regions[j].bar_offset && current_offset < manager->regions[j].bar_offset + manager->regions[j].size) {
        current_offset = manager->regions[j].bar_offset + manager->regions[j].size;
      }
    }

    /* 检查是否有足够空间 */
    if (current_offset + size <= manager->bar_info[i].size) {
      *bar_index = manager->bar_info[i].bar_index;
      *offset = current_offset;
      found_space = true;
      break;
    }
  }

  return found_space ? 0 : -ENOSPC;
}

/* 导出的共享内存操作接口 */
int kerneltracker_shm_read(int region_id, void *buffer, size_t offset, size_t count) {
  struct shared_memory_region *region;
  int ret = 0;

  if (!global_shm_manager || !global_shm_manager->is_initialized)
    return -ENODEV;

  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS)
    return -EINVAL;

  region = &global_shm_manager->regions[region_id];

  if (!region->is_allocated)
    return -ENODEV;

  if (offset + count > region->size)
    return -EINVAL;

  mutex_lock(&region->lock);

  if (region->virt_addr) {
    /* 使用memcpy_fromio确保从设备内存读取 */
    memcpy_fromio(buffer, (char *)region->virt_addr + offset, count);

    /* 刷新CPU缓存，确保读取到最新数据 */
    rmb(); /* 读内存屏障 */
  } else {
    ret = -ENODEV;
  }

  mutex_unlock(&region->lock);
  return ret;
}
EXPORT_SYMBOL(kerneltracker_shm_read);

int kerneltracker_shm_write(int region_id, const void *buffer, size_t offset, size_t count) {
  struct shared_memory_region *region;
  int ret = 0;

  if (!global_shm_manager || !global_shm_manager->is_initialized)
    return -ENODEV;

  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS)
    return -EINVAL;

  region = &global_shm_manager->regions[region_id];

  if (!region->is_allocated)
    return -ENODEV;

  if (offset + count > region->size)
    return -EINVAL;

  mutex_lock(&region->lock);

  if (region->virt_addr) {
    /* 使用memcpy_toio确保写入到设备内存 */
    memcpy_toio((char *)region->virt_addr + offset, buffer, count);

    /* 刷新CPU缓存，确保写入被提交到物理内存 */
    wmb(); /* 写内存屏障 */
  } else {
    ret = -ENODEV;
  }

  mutex_unlock(&region->lock);
  return ret;
}
EXPORT_SYMBOL(kerneltracker_shm_write);

int kerneltracker_read_ring_buf(int region_id, _kerneltracker_ring_buf_item **item) {
  struct shared_memory_region *region;
  int ret = 0;
  
  if(!item){
    KT_RING_ERR("kerneltracker_read_ring_buf: item is null");
    return -EINVAL;
  }

  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS){
    KT_RING_ERR("kerneltracker_read_ring_buf: region_id is invalid should between 0 and %d", MAX_SHARED_MEMORY_REGIONS - 1);
    return -EINVAL;
  }

  if (!global_shm_manager || !global_shm_manager->is_initialized){
    KT_RING_ERR("kerneltracker_read_ring_buf: global_shm_manager is not initialized");
    return -ENODEV;
  }

  region = &global_shm_manager->regions[region_id];

  if (!region->is_allocated)
    return -ENODEV;

  _kerneltracker_ring_buf *ring = (_kerneltracker_ring_buf *)region->virt_addr;

  if ((ret = _kerneltracker_ring_buf_pop(ring, item)) < 0) {
    return ret;
  }

  return 0;
}
EXPORT_SYMBOL(kerneltracker_read_ring_buf);

int kerneltracker_write_ring_buf(int region_id, _kerneltracker_ring_buf_item *item) {
  struct shared_memory_region *region;
  int ret = 0;

  if (!global_shm_manager || !global_shm_manager->is_initialized)
    return -ENODEV;

  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS)
    return -EINVAL;

  region = &global_shm_manager->regions[region_id];

  if (!region->is_allocated)
    return -ENODEV;

  _kerneltracker_ring_buf *ring = (_kerneltracker_ring_buf *)region->virt_addr;
#if RFVD_TAINT_DEBUG == 1
  pr_err("kerneltracker_write_ring_buf: region_id = %d, ring = %p\n", region_id, ring);
  pr_err("kerneltracker_write_ring_buf: ring = %p ring->length = %zu\n", ring, ring->length);
  pr_err("kerneltracker_write_ring_buf: ring->r_offset = %zu ring->w_offset = %zu\n", ring->r_offset, ring->w_offset);
  pr_err("kerneltracker_write_ring_buf: ring->free_length = %zu ring->item_cnt = %zu\n", ring->free_length, ring->item_cnt);
#endif

#ifdef __KERNEL__
  pr_err("kerneltracker_write_ring_buf: ring->futex_item_cnt = %d ring->futex_lock = %d\n", 
         atomic_read(&ring->futex_item_cnt), atomic_read(&ring->futex_lock));
#else
  pr_err("kerneltracker_write_ring_buf: ring->futex_item_cnt = %d ring->futex_lock = %d\n", 
         atomic_load(&ring->futex_item_cnt), atomic_load(&ring->futex_lock));
#endif
  if ((ret = _kerneltracker_ring_buf_push(ring, item)) < 0) {
    return ret;
  }

  return 0;
}
EXPORT_SYMBOL(kerneltracker_write_ring_buf);

int kerneltracker_shm_allocate(size_t size, int region_id) {
  if (!global_shm_manager)
    return -ENODEV;

  return allocate_shared_memory_region(global_shm_manager, size, region_id);
}
EXPORT_SYMBOL(kerneltracker_shm_allocate);

int kerneltracker_shm_get_phys_addr(int region_id, phys_addr_t *phys_addr) {
  struct shared_memory_region *region;

  if (!global_shm_manager || !global_shm_manager->is_initialized)
    return -ENODEV;

  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS)
    return -EINVAL;

  region = &global_shm_manager->regions[region_id];

  if (!region->is_allocated)
    return -ENODEV;

  mutex_lock(&region->lock);
  *phys_addr = region->phys_addr;
  mutex_unlock(&region->lock);

  return 0;
}
EXPORT_SYMBOL(kerneltracker_shm_get_phys_addr);

int kerneltracker_shm_get_size(int region_id, size_t *size) {
  struct shared_memory_region *region;

  if (!global_shm_manager || !global_shm_manager->is_initialized)
    return -ENODEV;

  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS)
    return -EINVAL;

  region = &global_shm_manager->regions[region_id];

  if (!region->is_allocated)
    return -ENODEV;

  mutex_lock(&region->lock);
  *size = region->size;
  mutex_unlock(&region->lock);

  return 0;
}
EXPORT_SYMBOL(kerneltracker_shm_get_size);

/* 模块初始化函数 */
static int __init uio_pci_kerneltracker_init(void) {
  int ret;

  pr_err("KernelTracker UIO PCI驱动加载\n");

  /* 在模块加载时就初始化共享内存管理器 */
  if (!global_shm_manager) {
    global_shm_manager = (struct shared_memory_manager *)kzalloc(sizeof(struct shared_memory_manager), GFP_KERNEL);
    if (!global_shm_manager) {
      pr_err("无法分配共享内存管理器\n");
      return -ENOMEM;
    }

    ret = init_shared_memory_manager(global_shm_manager);
    if (ret) {
      pr_err("初始化共享内存管理器失败: %d\n", ret);
      kfree(global_shm_manager);
      global_shm_manager = NULL;
      return ret;
    }

    pr_err("KernelTracker共享内存管理器初始化成功\n");
  }

  return pci_register_driver(&uio_pci_driver);
}

/* 模块退出函数 */
static void __exit uio_pci_kerneltracker_exit(void) {
  pci_unregister_driver(&uio_pci_driver);

  if (global_shm_manager) {
    cleanup_shared_memory_manager(global_shm_manager);
    kfree(global_shm_manager);
    global_shm_manager = NULL;
    pr_err("KernelTracker共享内存管理器清理完成\n");
  }

  pr_err("KernelTracker UIO PCI驱动卸载\n");
}

module_init(uio_pci_kerneltracker_init);
module_exit(uio_pci_kerneltracker_exit);
MODULE_VERSION(DRIVER_VERSION);
MODULE_LICENSE("GPL");
MODULE_AUTHOR(DRIVER_AUTHOR);
MODULE_DESCRIPTION(DRIVER_DESC);