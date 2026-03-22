# Meson 构建系统使用指南

## 概述

这个项目使用 Meson 构建系统来编译内核模块和用户态程序。

## 构建配置

### 1. 内核模块编译
- `uio_pci_kerneltracker.ko` - 主要的 UIO PCI 驱动
- `test_cross_os_communication.ko` - 跨OS通信测试模块

### 2. 用户态程序编译
- `test_hostos_reader` - HostOS 用户态监控程序（使用 clang 编译）
- `test_usage_user` - 基础用户态测试程序（可选）

## 使用方法

### 1. 配置构建环境

```bash
# 创建构建目录
mkdir build
cd build

# 配置 meson（需要指定 Linux 内核源码路径）
meson setup .. --prefix=/usr/local --linux_dir=/path/to/linux-kernel
```

### 2. 编译所有目标

```bash
# 编译所有默认目标
meson compile

# 或者使用 ninja
ninja
```

### 3. 编译特定目标

```bash
# 只编译内核模块
meson compile uio_pci_kerneltracker_build

# 只编译用户态程序
meson compile test_hostos_reader

# 编译可选的用户态程序
meson compile test_usage_user
```

### 4. 安装

```bash
# 安装到系统
meson install

# 或者安装到指定目录
meson install --destdir=/tmp/install
```

## 编译选项说明

### 内核模块编译选项
- 使用 `LLVM=1` 启用 LLVM 工具链
- 自动复制 `.ko` 文件到构建目录
- 支持模块安装到 `libdir/drivers`

### 用户态程序编译选项
- **编译器**: 默认使用 clang（如果可用），否则使用 gcc
- **编译标志**:
  - `-Wall -Wextra`: 启用所有警告
  - `-O2`: 优化级别 2
  - `-std=c99`: 使用 C99 标准
  - `-D_GNU_SOURCE`: 启用 GNU 扩展
- **链接库**: `-lpthread` 支持多线程

## 目录结构

```
src/vishmem_driver/
├── meson.build                    # Meson 构建配置
├── uio_pci_kerneltracker.c       # 主驱动源码
├── test_cross_os_communication.c # 跨OS通信测试模块
├── test_hostos_reader.c          # HostOS 用户态程序
├── test_usage_user.c             # 基础用户态测试程序
└── Makefile                      # 传统 Makefile（用于内核模块）
```

## 构建输出

### 内核模块
- `uio_pci_kerneltracker.ko`
- `test_cross_os_communication.ko`

### 用户态程序
- `test_hostos_reader` (可执行文件)
- `test_usage_user` (可执行文件，可选)

## 故障排除

### 1. 如果 clang 不可用
Meson 会自动回退到 gcc 编译器。

### 2. 如果内核模块编译失败
检查 `linux_dir` 选项是否正确设置：
```bash
meson configure -Dlinux_dir=/path/to/linux-kernel
```

### 3. 如果用户态程序编译失败
检查依赖库是否安装：
```bash
# Ubuntu/Debian
sudo apt-get install build-essential libc6-dev

# CentOS/RHEL
sudo yum groupinstall "Development Tools"
```

## 高级用法

### 1. 自定义编译选项
```bash
meson configure -Dc_args="-O3 -march=native"
```

### 2. 交叉编译
```bash
meson setup .. --cross-file=cross-file.txt
```

### 3. 调试构建
```bash
meson configure -Dbuildtype=debug
meson compile
```

## 与传统 Makefile 的对比

| 特性 | Makefile | Meson |
|------|----------|-------|
| 内核模块 | ✅ 支持 | ✅ 支持 |
| 用户态程序 | ✅ 支持 | ✅ 支持 |
| 依赖管理 | 手动 | 自动 |
| 跨平台 | 有限 | 优秀 |
| 配置选项 | 简单 | 丰富 |
| 构建速度 | 中等 | 快速 |

使用 Meson 构建系统可以更好地管理依赖关系和构建选项，同时保持与内核构建系统的兼容性。
