# Makefile for compiling taint runtime as kernel object files
# 使用内核构建系统编译 abi.c 和 taint_label.c 为 .o 文件

# 内核源码目录，可以通过环境变量或参数传入
KERNEL_DIR ?= /root/linux_debug_template_6_10/share/linux-6.17
# 内核构建系统在调用外部模块时会设置 $(src) 变量指向 Makefile 所在目录
# 如果没有设置 $(src)，则使用 $(shell pwd) 作为回退
MODULE_DIR := $(if $(src),$(src),$(shell pwd))
# 计算 include 目录的绝对路径
INCLUDE_DIR := $(shell cd $(MODULE_DIR)/../../include && pwd)

# 强制使用 clang 编译（与内核保持一致）
# 检查内核是否用 clang 编译，如果是则使用 clang
CC ?= clang
HOSTCC ?= clang

# 定义要编译的目标对象文件
obj-m := kt_runtime.o

# kt_runtime.o 由以下源文件组成（兼容不同 Kbuild 变量写法）
kt_runtime-objs := abi.o taint_label.o transport.o ../ring_buf/ring_buf.o 
kt_runtime-y    := abi.o taint_label.o transport.o ../ring_buf/ring_buf.o 

# 添加头文件搜索路径（使用绝对路径确保正确）
ccflags-y += -I$(INCLUDE_DIR)

# 添加调试信息
ccflags-y += -g
ccflags-y += -D__KERNEL__

# 默认目标：编译模块
all: modules

# 编译内核模块（虽然我们只需要 .o 文件）
modules:
	$(MAKE) -C $(KERNEL_DIR) M=$(MODULE_DIR) LLVM=1 modules

# 只编译 .o 文件（不链接成 .ko）
objects:
	@echo "构建 taint 模块..."
	@$(MAKE) -C $(KERNEL_DIR) M=$(MODULE_DIR) LLVM=1 modules || true
	@echo "========================================="
	@echo "重新链接 kt_runtime.o..."
	@ld -r abi.o taint_label.o transport.o ../ring_buf/ring_buf.o  -o kt_runtime.o
	@echo "编译完成! 生成的 .o 文件:"
	@echo "  - kt_runtime.o "
	@echo "========================================="

# 清理编译产物
clean:
	$(MAKE) -C $(KERNEL_DIR) M=$(MODULE_DIR) LLVM=1 clean

# 安装目标 .o 文件到指定目录
install-objects: objects
	@mkdir -p $(DESTDIR)/lib/kerneltracker
	cp kt_runtime.o $(DESTDIR)/lib/kerneltracker/
	@echo "已安装 .o 文件到 $(DESTDIR)/lib/kerneltracker/"

.PHONY: all modules objects clean install-objects

