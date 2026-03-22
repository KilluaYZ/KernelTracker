#!/bin/bash
# 测试修复后的模块是否能正常加载

set -e

echo "=========================================="
echo "测试插桩后的内核模块加载"
echo "=========================================="

# 检查是否存在修复后的模块
if [ ! -f "qemu_edu_driver.instrument.ko.fixed" ]; then
    echo "[ERROR] 找不到修复后的模块文件"
    echo "请先运行: ./quick_fix.sh"
    exit 1
fi

# 卸载已有模块（如果存在）
echo "[1] 卸载旧模块..."
sudo rmmod qemu_edu_driver 2>/dev/null || echo "  (没有已加载的模块)"

# 清理dmesg
echo "[2] 清理内核日志..."
sudo dmesg -C

# 加载修复后的模块
echo "[3] 加载修复后的模块..."
if sudo insmod qemu_edu_driver.instrument.ko.fixed; then
    echo "  ✓ 模块加载成功！"
else
    echo "  ✗ 模块加载失败"
    exit 1
fi

# 等待一下
sleep 1

# 显示内核日志
echo "[4] 内核日志输出:"
echo "=========================================="
dmesg | tail -25
echo "=========================================="

# 检查模块是否加载
echo "[5] 验证模块状态:"
if lsmod | grep -q qemu_edu_driver; then
    echo "  ✓ 模块已成功加载到内核"
    echo ""
    lsmod | grep qemu_edu_driver
else
    echo "  ✗ 模块未在lsmod中找到"
    exit 1
fi

# 检查设备节点
echo "[6] 检查设备节点:"
if [ -e /dev/edu ]; then
    echo "  ✓ 设备节点 /dev/edu 已创建"
    ls -l /dev/edu
else
    echo "  ⚠ 设备节点 /dev/edu 未找到（可能QEMU设备未启动）"
fi

echo ""
echo "=========================================="
echo "✓ 测试完成！模块加载成功"
echo "=========================================="
echo ""
echo "提示："
echo "  - 卸载模块: sudo rmmod qemu_edu_driver"
echo "  - 查看日志: dmesg | grep qemu_edu"
echo "  - 模块信息: modinfo qemu_edu_driver.instrument.ko.fixed"

