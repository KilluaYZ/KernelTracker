# __patchable_function_entries Section 重复问题解决方案

## 问题描述

加载插桩后的内核模块时出现以下错误：

```
sysfs: cannot create duplicate filename '/module/qemu_edu_driver/sections/__patchable_function_entries'
```

**根本原因：** 插桩后的模块包含多个重复的 `__patchable_function_entries` section。这是因为：
1. 主模块在编译时生成了一个 `__patchable_function_entries` section
2. kt_runtime.o（abi.o 和 taint_label.o）在编译时也各自生成了这个section
3. 链接时这些section没有合并，导致最终的.ko文件包含多个同名section
4. Linux内核的模块加载器无法处理同名section的重复，导致加载失败

**验证方法：**
```bash
# 原始模块（正常）
readelf -S qemu_edu_driver.ko | grep -c "__patchable_"
# 输出: 1

# 插桩后模块（异常）
readelf -S qemu_edu_driver.instrument.ko | grep -c "__patchable_"
# 输出: 4 (或更多)
```

## 解决方案

### 方案1：快速修复（临时方案）

如果你已经有插桩后的模块，想快速修复：

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/examples/edu_driver
./quick_fix.sh
sudo insmod qemu_edu_driver.instrument.ko.fixed
```

**优点：** 快速，不需要重新编译  
**缺点：** 删除了所有patchable section，可能影响某些内核功能（如ftrace）

### 方案2：重新编译（推荐）

修改已完成：`llvm/src/taint/Makefile` 已添加 `-fno-patchable-function-entry` 选项

执行以下步骤重新编译：

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/examples/edu_driver
./fix_patchable_section.sh
```

该脚本会：
1. 重新编译 kt_runtime（禁用patchable-function-entry）
2. 重新安装 kt_runtime 到 install 目录
3. 重新编译并插桩 edu_driver
4. 验证修复结果

**优点：** 根本性解决问题，不影响功能  
**缺点：** 需要重新编译，耗时较长

### 方案3：手动修复现有模块

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/examples/edu_driver

# 备份
cp qemu_edu_driver.instrument.ko qemu_edu_driver.instrument.ko.backup

# 删除重复的section
objcopy -R __patchable_function_entries \
  qemu_edu_driver.instrument.ko \
  qemu_edu_driver.instrument.ko.fixed

# 加载
sudo insmod qemu_edu_driver.instrument.ko.fixed
```

## 为什么会有 "out-of-tree module taints kernel" 警告

这是正常的警告，表示你加载的是树外模块（不是内核源码树的一部分）。这不是错误，只是内核的一个警告标记。

要避免这个警告，需要：
1. 使用与内核完全相同的编译配置
2. 或者在内核编译时关闭某些安全检查

但这不影响模块的正常使用。

## 验证修复

加载模块后，如果看到以下输出，说明修复成功：

```
[  xxx.xxx] qemu_edu_driver: loading out-of-tree module taints kernel.
[  xxx.xxx] [qemu_edu] probe
[  xxx.xxx] [qemu_edu] After 'edu_dev = kzalloc(sizeof(*edu_dev), GFP_KERNEL);'
...
[  xxx.xxx] [qemu_edu] probe sucessfully.
[  xxx.xxx] [qemu_edu] Init sucessfully.
```

**关键是不应该再有 sysfs duplicate filename 错误。**

## 参考

- `__patchable_function_entries` 是用于支持动态代码patching的section
- 它由 GCC/Clang 的 `-fpatchable-function-entry` 选项生成
- 用于支持内核的ftrace、livepatch等功能
- 对于插桩分析，这个功能不是必需的，可以安全禁用

