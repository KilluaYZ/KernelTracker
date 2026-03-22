# KernelTracker UIO PCI 驱动 - 共享内存接口

这个内核模块提供了共享内存的读写接口，允许其他内核模块通过导出的函数来访问共享内存。

## 功能特性

- **共享内存管理**: 支持最多4个共享内存区域
- **线程安全**: 使用互斥锁保护共享内存访问
- **内核接口**: 导出函数供其他内核模块使用
- **UIO支持**: 保持原有的UIO PCI设备支持

## 导出的接口函数

### 1. kerneltracker_shm_allocate()
```c
int kerneltracker_shm_allocate(size_t size, int *region_id);
```
- **功能**: 分配指定大小的共享内存区域
- **参数**: 
  - `size`: 要分配的内存大小（字节）
  - `region_id`: 返回的区域ID
- **返回值**: 成功返回0，失败返回负错误码

### 2. kerneltracker_shm_read()
```c
int kerneltracker_shm_read(int region_id, void *buffer, size_t offset, size_t count);
```
- **功能**: 从共享内存区域读取数据
- **参数**:
  - `region_id`: 共享内存区域ID
  - `buffer`: 目标缓冲区
  - `offset`: 读取偏移量
  - `count`: 读取字节数
- **返回值**: 成功返回0，失败返回负错误码

### 3. kerneltracker_shm_write()
```c
int kerneltracker_shm_write(int region_id, const void *buffer, size_t offset, size_t count);
```
- **功能**: 向共享内存区域写入数据
- **参数**:
  - `region_id`: 共享内存区域ID
  - `buffer`: 源缓冲区
  - `offset`: 写入偏移量
  - `count`: 写入字节数
- **返回值**: 成功返回0，失败返回负错误码

### 4. kerneltracker_shm_get_phys_addr()
```c
int kerneltracker_shm_get_phys_addr(int region_id, phys_addr_t *phys_addr);
```
- **功能**: 获取共享内存区域的物理地址
- **参数**:
  - `region_id`: 共享内存区域ID
  - `phys_addr`: 返回的物理地址
- **返回值**: 成功返回0，失败返回负错误码

### 5. kerneltracker_shm_get_size()
```c
int kerneltracker_shm_get_size(int region_id, size_t *size);
```
- **功能**: 获取共享内存区域的大小
- **参数**:
  - `region_id`: 共享内存区域ID
  - `size`: 返回的大小
- **返回值**: 成功返回0，失败返回负错误码

## 使用方法

### 1. 编译驱动
```bash
make -C /lib/modules/$(uname -r)/build M=$(pwd) modules
```

### 2. 加载驱动
```bash
# 首先绑定PCI设备到驱动
echo "8086 10f5" > /sys/bus/pci/drivers/uio_pci_kerneltracker/new_id
echo -n 0000:00:19.0 > /sys/bus/pci/drivers/e1000e/unbind
echo -n 0000:00:19.0 > /sys/bus/pci/drivers/uio_pci_kerneltracker/bind

# 然后加载模块
insmod uio_pci_kerneltracker.ko
```

### 3. 在其他内核模块中使用

```c
#include "kerneltracker_shm.h"

int my_module_init(void)
{
    int region_id;
    char data[] = "Hello World";
    char buffer[256];
    
    // 分配共享内存
    if (kerneltracker_shm_allocate(1024, &region_id) < 0) {
        pr_err("无法分配共享内存\n");
        return -ENOMEM;
    }
    
    // 写入数据
    kerneltracker_shm_write(region_id, data, 0, strlen(data) + 1);
    
    // 读取数据
    kerneltracker_shm_read(region_id, buffer, 0, strlen(data) + 1);
    
    pr_info("读取到的数据: %s\n", buffer);
    
    return 0;
}
```

## 错误码

- `-ENODEV`: 设备未初始化或区域未分配
- `-EINVAL`: 无效参数
- `-ENOMEM`: 内存分配失败
- `-ENOSPC`: 没有可用的共享内存区域

## 注意事项

1. **线程安全**: 所有共享内存操作都是线程安全的
2. **内存管理**: 共享内存区域在驱动卸载时自动释放
3. **区域限制**: 最多支持4个并发共享内存区域
4. **大小限制**: 每个区域最大1MB（可配置）

## 示例代码

参考 `example_usage.c` 文件，其中包含了完整的使用示例。

## 许可证

GPL v3
