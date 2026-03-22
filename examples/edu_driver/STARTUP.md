# 🚀 快速开始 - 5分钟解决插桩模块加载问题

## 问题现象
```
sysfs: cannot create duplicate filename '/module/qemu_edu_driver/sections/__patchable_function_entries'
```

## 立即解决（30秒）⚡

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/examples/edu_driver

# 1. 运行修复脚本
./quick_fix.sh

# 2. 加载修复后的模块
sudo insmod qemu_edu_driver.instrument.ko.fixed

# 3. 验证成功
dmesg | tail -10
```

✅ **完成！** 如果看到以下输出，说明成功了：
```
[qemu_edu] probe sucessfully.
[qemu_edu] Init sucessfully.
```

---

## 测试验证

```bash
# 运行自动测试
./test_load.sh
```

---

## 根本解决（5-10分钟）🔧

如果你想彻底解决问题，避免以后再次出现：

```bash
cd /root/rfuzzer/analyser/taint_analyser/kerneltracker/examples/edu_driver

# 运行完整修复（会重新编译）
./fix_patchable_section.sh
```

这会：
1. 修复 kt_runtime 的编译选项
2. 重新编译所有组件
3. 重新插桩模块
4. 生成不含重复section的模块

---

## 常用命令

```bash
# 卸载模块
sudo rmmod qemu_edu_driver

# 查看模块状态
lsmod | grep qemu_edu_driver

# 查看内核日志
dmesg | grep qemu_edu

# 分析section（调试用）
./analyze_sections.sh
```

---

## 需要帮助？

查看详细文档：
- `解决方案总结.md` - 完整技术文档（推荐）
- `README_FIX.zh.md` - 用户指南
- `PATCHABLE_SECTION_FIX.md` - 英文技术文档

---

**问题已解决！🎉**

