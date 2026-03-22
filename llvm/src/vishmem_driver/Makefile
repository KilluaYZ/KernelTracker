# Makefile for KernelTracker UIO driver and test programs

# 使用不同的模块名来避免循环依赖
obj-m += uio_pci_kerneltracker_driver.o
obj-m += test_cross_os_communication_driver.o

# 为了让 "ring_buf/ring_buf.h" 可被找到，加入父目录到头文件搜索路径
ccflags-y += -I$(src)/../../include

# 指定每个模块的组合对象（避免循环依赖）
# 注意：模块名和源文件名不能相同，这里使用不同的名称
uio_pci_kerneltracker_driver-objs := uio_pci_kerneltracker.o ../ring_buf/ring_buf.o
test_cross_os_communication_driver-objs := test_cross_os_communication.o ../ring_buf/ring_buf.o

# 内核源码路径（需要根据实际情况修改）
KERNEL_DIR ?= /root/linux_debug_template_6_10/share/linux-6.17
# 内核构建系统在调用外部模块时会设置 $(src) 变量指向 Makefile 所在目录
# 如果没有设置 $(src)，则使用 $(shell pwd) 作为回退
MODULE_DIR := $(if $(src),$(src),$(shell pwd))

# 编译内核模块
all:
	$(MAKE) -C $(KERNEL_DIR) M=$(MODULE_DIR) LLVM=1 modules

# 只编译 .o 文件（不链接成 .ko）
objects:
	$(MAKE) -C $(KERNEL_DIR) M=$(MODULE_DIR) LLVM=1 modules || true
	@echo "========================================="
	@echo "编译完成! 生成的 .o 文件:"
	@echo "  - uio_pci_kerneltracker.o "
	@echo "========================================="

# 清理
clean:
	$(MAKE) -C $(KERNEL_DIR) M=$(MODULE_DIR) LLVM=1 clean
	rm -f test_hostos_reader test_usage_user

# 帮助信息
help:
	@echo "可用目标:"
	@echo "  all              - 编译所有内核模块"
	@echo "  test_hostos_reader - 编译HostOS用户态程序"
	@echo "  test_usage_user  - 编译基础用户态测试程序"
	@echo "  clean            - 清理编译文件"
	@echo "  help             - 显示此帮助信息"

.PHONY: all clean