#!/bin/bash
# 快速修复：直接删除插桩后模块中多余的 __patchable_function_entries section
# 注意：这是临时方案，建议使用 fix_patchable_section.sh 重新编译

set -e

if [ ! -f "qemu_edu_driver.instrument.ko" ]; then
    echo "[ERROR] 找不到 qemu_edu_driver.instrument.ko"
    exit 1
fi

echo "[INFO] 备份原始插桩模块..."
cp qemu_edu_driver.instrument.ko qemu_edu_driver.instrument.ko.backup

echo "[INFO] 删除所有 __patchable_function_entries section..."
# 方法1：使用 objcopy 删除所有 patchable section
objcopy -R __patchable_function_entries qemu_edu_driver.instrument.ko qemu_edu_driver.instrument.ko.fixed

echo "[INFO] 验证修复结果..."
echo "修复前的section数量:"
readelf -S qemu_edu_driver.instrument.ko.backup | grep -c "__patchable_" || echo "0"

echo "修复后的section数量:"
readelf -S qemu_edu_driver.instrument.ko.fixed | grep -c "__patchable_" || echo "0"

echo ""
echo "[SUCCESS] 修复完成！使用以下命令加载:"
echo "  sudo insmod qemu_edu_driver.instrument.ko.fixed"
echo ""
echo "注意：这只是临时方案，建议运行 ./fix_patchable_section.sh 重新编译"

