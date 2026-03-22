# 示例 Makefile: 如何在编译内核模块时链接 kt_runtime.o
# 
# 假设你有一个内核模块 my_driver.c，需要链接 kt_runtime 的 .o 文件
#
# 使用方法:
#   1. 将此文件内容复制到你的模块目录的 Makefile 中
#   2. 修改 obj-m 为你的模块名
#   3. 修改 KT_RUNTIME_PATH 为 kt_runtime.o 的实际路径

# 定义你的模块名（.ko 文件名）
obj-m := my_driver.o

# 定义模块由哪些 .o 文件组成
# 方式1: 链接已编译好的 kt_runtime.o
# my_driver-objs := my_driver_main.o /path/to/kt_runtime.o

# 方式2: 链接单独的 abi.o 和 taint_label.o
# my_driver-objs := my_driver_main.o /path/to/abi.o /path/to/taint_label.o

# 方式3: 使用变量指定路径（推荐）
KT_RUNTIME_PATH ?= $(HOME)/rfuzzer/analyser/taint_analyser/kerneltracker/llvm/install/lib/kerneltracker

# 如果你的源文件名和模块名不同，需要指定依赖的 .o 文件
# 例如：my_driver.ko 由 qemu_edu_driver.c 编译而来
# my_driver-objs := qemu_edu_driver.o $(KT_RUNTIME_PATH)/kt_runtime.o

# 或者分别链接
my_driver-objs := qemu_edu_driver.o \
                  $(KT_RUNTIME_PATH)/abi.o \
                  $(KT_RUNTIME_PATH)/taint_label.o

# 内核源码目录
KERNEL_DIR ?= /root/linux_debug_template_6_10/share/linux-6.17

# 添加头文件搜索路径
ccflags-y += -I$(HOME)/rfuzzer/analyser/taint_analyser/kerneltracker/llvm/install/include

# 添加调试信息
ccflags-y += -g

modules:
	$(MAKE) -C $(KERNEL_DIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KERNEL_DIR) M=$(PWD) clean

.PHONY: modules clean

