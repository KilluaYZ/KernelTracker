obj-m	:= qemu_edu_driver.o
# KERNEL_DIR ?= /lib/modules/$(shell uname -r)/build
# KERNEL_DIR ?= /root/linux_debug_template_6_10/share/v6.10/
KERNEL_DIR ?= /root/linux_debug_template_6_10/share/linux-6.17/

# 为该外部模块追加调试信息
ccflags-y += -g

modules:
	make -C $(KERNEL_DIR) M=$(PWD) KCFLAGS='-g' modules

test:
	$(CC) user_test.c -o user_test
	sudo ./user_test

clean:
	make -C $(KERNEL_DIR) M=$(PWD) clean

.PHONY: modules test clean
