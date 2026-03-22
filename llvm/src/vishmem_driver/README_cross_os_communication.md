# GuestOS内核态与HostOS用户态跨OS通信指南

## 概述

这个项目实现了通过QEMU的ivshmem设备实现GuestOS内核态与HostOS用户态之间的通信。

## 架构说明

```
HostOS用户态程序 ←→ /dev/shm/ivshmem.bin ←→ QEMU ivshmem设备 ←→ GuestOS内核态程序
```

## 文件说明

### 内核模块（在GuestOS中运行）
- `uio_pci_kerneltracker.c` - 主要的UIO PCI驱动，管理BAR内存
- `test_usage.c` - 基础测试模块
- `test_cross_os_communication.c` - 跨OS通信测试模块

### 用户态程序（在HostOS中运行）
- `test_usage_user.c` - 基础用户态测试程序
- `test_hostos_reader.c` - HostOS用户态监控程序

## 使用步骤

### 1. 编译内核模块（在GuestOS中）

```bash
# 编译所有模块
make all

# 编译用户态程序
make test_hostos_reader
make test_usage_user
```

### 2. 在GuestOS中加载驱动

```bash
# 加载主驱动
sudo insmod uio_pci_kerneltracker.ko

# 加载跨OS通信测试模块
sudo insmod test_cross_os_communication.ko
```

### 3. 在HostOS中运行监控程序

```bash
# 编译HostOS程序
gcc -o test_hostos_reader test_hostos_reader.c

# 运行监控程序
./test_hostos_reader
```

## 关键改进

### 1. 内存同步优化
- 使用`memcpy_toio`和`memcpy_fromio`确保设备内存访问
- 添加内存屏障（`wmb()`和`rmb()`）确保缓存一致性
- 使用`ioremap`正确映射PCI BAR内存

### 2. 跨OS通信机制
- GuestOS内核态程序定期向共享内存写入数据
- HostOS用户态程序监控共享内存变化
- 通过ivshmem设备实现真正的物理内存共享

### 3. 测试功能
- 定时器驱动的数据写入（每5秒）
- 实时数据监控和显示
- 信号处理支持优雅退出

## 故障排除

### 1. 如果HostOS看不到GuestOS的数据
- 检查QEMU启动参数中的ivshmem配置
- 确认共享内存文件`/dev/shm/ivshmem.bin`存在
- 检查GuestOS中的驱动是否正确加载

### 2. 如果数据不同步
- 确认使用了`memcpy_toio`和`memcpy_fromio`
- 检查内存屏障是否正确添加
- 验证BAR内存映射是否正确

### 3. 调试信息
- 查看内核日志：`dmesg | grep -i kerneltracker`
- 检查UIO设备：`ls /dev/uio*`
- 验证PCI设备：`lspci -v`

## 预期输出

### GuestOS内核日志
```
[   40.400688] uio_pci_kerneltracker 0000:00:06.0: Mapped BAR 2: phys=0xfd000000, size=0x1000000, virt=00000000a6f7437e
[   70.563478] 开始跨OS通信测试
[   70.563483] GuestOS写入初始数据: GuestOS Kernel Initial Message
[   75.563502] GuestOS写入: GuestOS Message #1 at jiffies=12345
```

### HostOS用户态输出
```
HostOS用户态程序启动，正在监控GuestOS内核态数据...
成功打开共享内存文件，文件描述符: 3
文件大小: 16777216 字节
成功映射文件到内存，地址: 0x7f8b4c000000
开始监控GuestOS数据...
按Ctrl+C退出程序

[Mon Jan 20 10:30:00 2025] HostOS读取到GuestOS数据: GuestOS Kernel Initial Message
[Mon Jan 20 10:30:05 2025] HostOS读取到GuestOS数据: GuestOS Message #1 at jiffies=12345
```

## 技术细节

### 内存映射关系
- QEMU ivshmem设备映射到PCI BAR 2
- 物理地址：0xfd000000
- 大小：16MB (0x1000000)
- GuestOS内核通过ioremap访问
- HostOS用户态通过mmap访问

### 数据同步机制
- 使用内存屏障确保写入顺序
- 通过设备内存访问函数确保缓存一致性
- 定时器驱动的定期数据更新

这个实现确保了GuestOS内核态和HostOS用户态之间的可靠通信。
