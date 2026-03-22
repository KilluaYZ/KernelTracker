# 内核模块插桩后加载失败问题解决

## 问题总结

您遇到的问题是：**插桩后的内核模块加载时出现 `__patchable_function_entries` section重复错误**

### 错误信息
```
sysfs: cannot create duplicate filename '/module/qemu_edu_driver/sections/__patchable_function_entries'
```

### 根本原因
1. ✅ **未插桩的模块**：只有1个 `__patchable_function_entries` section → 正常加载
2. ❌ **插桩后的模块**：有4个重复的 `__patchable_function_entries` section → 加载失败

这是因为在插桩时链接了 `kt_runtime.o`（包含 `abi.o` 和 `taint_label.o`），它们各自都包含这个section，导致重复。

## 快速解决（已完成）

我已经为您创建了修复脚本并运行：

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/examples/edu_driver
./quick_fix.sh
```

✅ **修复结果：**
- 修复前：4个重复section
- 修复后：0个section（已全部删除）
- 生成的文件：`qemu_edu_driver.instrument.ko.fixed`

### 现在可以加载修复后的模块

```bash
# 如果之前加载了模块，先卸载
sudo rmmod qemu_edu_driver 2>/dev/null || true

# 加载修复后的模块
sudo insmod qemu_edu_driver.instrument.ko.fixed

# 验证加载成功
dmesg | tail -20
```

应该能看到类似输出：
```
[qemu_edu] probe
[qemu_edu] After 'edu_dev = kzalloc(sizeof(*edu_dev), GFP_KERNEL);'
...
[qemu_edu] probe sucessfully.
[qemu_edu] Init sucessfully.
```

## 长期解决方案（推荐）

虽然快速修复能解决问题，但建议重新编译以获得更好的兼容性：

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/examples/edu_driver
./fix_patchable_section.sh
```

这个脚本会：
1. 重新编译 kt_runtime（已添加 `-fno-patchable-function-entry` 编译选项）
2. 重新插桩 edu_driver
3. 生成不包含重复section的干净模块

## 关于 "out-of-tree module taints kernel" 警告

这是**正常警告**，不是错误：
- **Taint**: 表示内核被标记为"污染"（因为加载了树外模块）
- **O=OOT_MODULE**: Out-Of-Tree Module（树外模块）

这不影响模块功能，只是内核的一个标记，表示当前内核状态可能与标准内核不同。

## 文件说明

- `quick_fix.sh` - 快速修复脚本（删除重复section）
- `fix_patchable_section.sh` - 完整重新编译脚本
- `PATCHABLE_SECTION_FIX.md` - 详细技术文档
- `qemu_edu_driver.instrument.ko.fixed` - 修复后的模块（可直接加载）
- `qemu_edu_driver.instrument.ko.backup` - 原始插桩模块备份

## 技术细节

`__patchable_function_entries` section是什么？
- 用于支持动态代码patching
- 由 `-fpatchable-function-entry` 编译选项生成
- 支持内核的 ftrace、livepatch 等功能
- 对于污点分析，这个功能不是必需的

## 验证修复

```bash
# 查看section数量
readelf -S qemu_edu_driver.ko | grep -c "__patchable_"              # 原始: 1
readelf -S qemu_edu_driver.instrument.ko | grep -c "__patchable_"   # 插桩前: 4
readelf -S qemu_edu_driver.instrument.ko.fixed | grep -c "__patchable_"  # 修复后: 0
```

## 需要帮助？

如果遇到其他问题：
1. 检查内核日志：`dmesg | tail -50`
2. 检查模块信息：`modinfo qemu_edu_driver.instrument.ko.fixed`
3. 查看详细文档：`cat PATCHABLE_SECTION_FIX.md`

