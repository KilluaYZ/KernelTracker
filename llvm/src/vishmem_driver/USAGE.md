# KernelTracker 共享内存驱动使用指南

## 概述

我已经成功修改了您的内核模块，添加了共享内存的读写接口。现在其他内核模块可以通过导出的函数来访问共享内存。

## 主要修改内容

### 1. 添加了共享内存管理结构
- `shared_memory_region`: 管理单个共享内存区域
- `shared_memory_manager`: 全局共享内存管理器
- 支持最多4个并发共享内存区域

### 2. 实现了导出的接口函数
- `kerneltracker_shm_allocate()`: 分配共享内存区域
- `kerneltracker_shm_read()`: 读取共享内存数据
- `kerneltracker_shm_write()`: 写入共享内存数据
- `kerneltracker_shm_get_phys_addr()`: 获取物理地址
- `kerneltracker_shm_get_size()`: 获取区域大小

### 3. 线程安全设计
- 使用互斥锁保护共享内存访问
- 每个区域独立的锁机制
- 全局锁保护管理器操作

## 文件结构

```
src/vishmem_driver/
├── uio_pci_kerneltracker.c    # 主驱动文件（修改后）
├── test_simple.c              # 简化测试版本
├── test_usage.c               # 使用示例
├── example_usage.c            # 完整使用示例
├── kerneltracker_shm.h        # 头文件
├── Makefile                   # 编译配置
├── README.md                  # 详细文档
└── USAGE.md                   # 本文件
```

## 编译和测试

### 1. 编译所有模块
```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/llvm/src/vishmem_driver
make -C /lib/modules/$(uname -r)/build M=$(pwd) modules
```

### 2. 测试简化版本（推荐）
```bash
# 加载简化测试驱动
sudo insmod test_simple.ko

# 加载使用示例
sudo insmod test_usage.ko

# 查看内核日志
dmesg | tail -20

# 卸载模块
sudo rmmod test_usage
sudo rmmod test_simple
```

### 3. 测试完整版本
```bash
# 加载主驱动（需要PCI设备）
sudo insmod uio_pci_kerneltracker.ko

# 加载使用示例
sudo insmod example_usage.ko
```

## 在其他内核模块中使用

### 1. 包含头文件
```c
#include "kerneltracker_shm.h"
```

### 2. 基本使用流程
```c
int my_module_init(void)
{
    int region_id;
    char data[] = "Hello World";
    char buffer[256];
    phys_addr_t phys_addr;
    size_t size;
    
    // 1. 分配共享内存
    if (kerneltracker_shm_allocate(1024, &region_id) < 0) {
        pr_err("无法分配共享内存\n");
        return -ENOMEM;
    }
    
    // 2. 获取物理地址（可选）
    kerneltracker_shm_get_phys_addr(region_id, &phys_addr);
    pr_info("物理地址: 0x%llx\n", (unsigned long long)phys_addr);
    
    // 3. 写入数据
    kerneltracker_shm_write(region_id, data, 0, strlen(data) + 1);
    
    // 4. 读取数据
    kerneltracker_shm_read(region_id, buffer, 0, strlen(data) + 1);
    
    // 5. 验证数据
    pr_info("读取到的数据: %s\n", buffer);
    
    return 0;
}
```

## 接口函数详解

### kerneltracker_shm_allocate()
```c
int kerneltracker_shm_allocate(size_t size, int *region_id);
```
- **功能**: 分配指定大小的共享内存区域
- **参数**: 
  - `size`: 内存大小（字节）
  - `region_id`: 返回的区域ID
- **返回值**: 成功返回0，失败返回负错误码

### kerneltracker_shm_read()
```c
int kerneltracker_shm_read(int region_id, void *buffer, size_t offset, size_t count);
```
- **功能**: 从共享内存读取数据
- **参数**:
  - `region_id`: 区域ID
  - `buffer`: 目标缓冲区
  - `offset`: 读取偏移量
  - `count`: 读取字节数
- **返回值**: 成功返回0，失败返回负错误码

### kerneltracker_shm_write()
```c
int kerneltracker_shm_write(int region_id, const void *buffer, size_t offset, size_t count);
```
- **功能**: 向共享内存写入数据
- **参数**:
  - `region_id`: 区域ID
  - `buffer`: 源缓冲区
  - `offset`: 写入偏移量
  - `count`: 写入字节数
- **返回值**: 成功返回0，失败返回负错误码

## 错误处理

常见错误码：
- `-ENODEV`: 设备未初始化或区域未分配
- `-EINVAL`: 无效参数
- `-ENOMEM`: 内存分配失败
- `-ENOSPC`: 没有可用的共享内存区域

## 注意事项

1. **线程安全**: 所有操作都是线程安全的
2. **内存管理**: 共享内存区域在驱动卸载时自动释放
3. **区域限制**: 最多支持4个并发区域
4. **大小限制**: 每个区域最大1MB（可配置）

## 故障排除

### 编译错误
如果遇到编译错误，请检查：
1. 内核头文件是否正确安装
2. 编译环境是否正确配置
3. 依赖的头文件是否存在

### 运行时错误
如果模块加载失败：
1. 检查内核日志：`dmesg | tail -20`
2. 确认依赖模块已加载
3. 检查权限：需要root权限加载内核模块

### 共享内存访问失败
如果共享内存操作失败：
1. 确认驱动已正确加载
2. 检查区域ID是否有效
3. 验证偏移量和大小是否超出范围

## 性能考虑

1. **内存分配**: 使用vmalloc()分配虚拟内存
2. **锁机制**: 细粒度锁设计，减少锁竞争
3. **内存对齐**: 自动处理内存对齐问题
4. **错误处理**: 完善的错误检查和恢复机制

## 扩展功能

如果需要更多功能，可以考虑：
1. 增加内存区域数量限制
2. 添加内存统计信息
3. 实现内存映射功能
4. 添加调试和监控接口

## 总结

现在您的内核模块已经具备了完整的共享内存读写接口，其他内核模块可以通过导出的函数来访问共享内存。这个设计是线程安全的，支持多个并发访问，并且提供了完善的错误处理机制。
