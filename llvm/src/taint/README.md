# KernelTracker Runtime 编译指南

本目录包含 KernelTracker 的运行时代码，用于在内核模块中提供污点追踪功能。

## 文件说明

- `abi.c` - 污点追踪的 ABI 接口实现
- `taint_label.c` - 污点标签管理的核心实现
- `Makefile` - 使用内核构建系统编译 .o 文件
- `meson.build` - 集成到 meson 构建系统

## 编译方式

### 方式 1: 使用 Meson 构建（推荐）

在项目根目录执行：

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/llvm
meson setup build -Dlinux_dir=/path/to/linux-source
ninja -C build
ninja -C build install
```

编译后的 `.o` 文件将安装到：`install/lib/kerneltracker/`

### 方式 2: 直接使用 Makefile

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/llvm/src/taint
make KERNEL_DIR=/path/to/linux-source objects
```

这将生成：
- `abi.o` - abi.c 的目标文件
- `taint_label.o` - taint_label.c 的目标文件
- `kt_runtime.o` - 包含上述两个文件的合并目标文件

## 在内核模块中使用

### 步骤 1: 在你的驱动代码中包含头文件

```c
#include "taint/abi.h"

// 在模块初始化时调用
static int __init my_driver_init(void) {
    __kerneltracker_initialize();
    // ... 其他初始化代码
    return 0;
}

// 使用污点追踪 API
void my_function(void *data, size_t size) {
    taint_label_t label = __kerneltracker_create_label();
    __kerneltracker_set_label(data, label, size);
    // ...
}
```

### 步骤 2: 修改你的 Makefile

```makefile
obj-m := my_driver.o

# 链接 kt_runtime
KT_RUNTIME_PATH := /path/to/kerneltracker/llvm/install/lib/kerneltracker
my_driver-objs := my_driver_main.o $(KT_RUNTIME_PATH)/kt_runtime.o

# 添加头文件路径
ccflags-y += -I/path/to/kerneltracker/llvm/install/include

KERNEL_DIRR ?= /lib/modules/$(shell uname -r)/build

modules:
	$(MAKE) -C $(KERNEL_DIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KERNEL_DIR) M=$(PWD) clean
```

### 步骤 3: 编译你的内核模块

```bash
make modules
```

## API 说明

主要的污点追踪 API（在 `taint/abi.h` 中定义）：

- `__kerneltracker_initialize()` - 初始化污点追踪系统
- `__kerneltracker_create_label()` - 创建新的污点标签
- `__kerneltracker_set_label(addr, label, size)` - 为内存地址设置污点标签
- `__kerneltracker_get_label(addr)` - 获取内存地址的污点标签
- `__kerneltracker_union_labels(l1, l2)` - 合并两个污点标签
- `__kerneltracker_union_load(addr, size)` - 获取内存范围的联合污点标签
- `__kerneltracker_memcopy_label(src, dst, size)` - 复制污点标签

## 注意事项

1. **这些代码只能在内核上下文中运行**，不能在用户态使用
2. **必须在模块初始化时调用 `__kerneltracker_initialize()`**
3. 编译时必须使用与目标内核相同的内核源码树
4. 确保头文件路径正确，包含 `taint/abi.h` 和 `taint/taint_label.h`

## 常见问题

### Q: 编译时找不到内核头文件？
A: 确保 `KERNEL_DIR` 指向正确的内核源码目录，并且该目录已经配置过（`make menuconfig` 或存在 `.config` 文件）

### Q: 链接时报 undefined reference 错误？
A: 检查是否正确指定了 `kt_runtime.o` 或 `abi.o` + `taint_label.o` 的路径，并且这些文件已经编译

### Q: 如何调试？
A: 使用 `ccflags-y += -g` 添加调试信息，使用 `printk` 或 `TAINT_INFO`/`TAINT_ERR` 宏输出日志

## 示例

参考 `examples/link_kt_runtime_example.mk` 获取完整的 Makefile 示例。

