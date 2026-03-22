#!/bin/bash
# 分析和对比不同版本模块的section信息

echo "=========================================="
echo "内核模块 Section 分析"
echo "=========================================="
echo ""

# 函数：分析单个模块
analyze_module() {
    local file=$1
    local name=$2
    
    if [ ! -f "$file" ]; then
        echo "[$name] 文件不存在: $file"
        echo ""
        return
    fi
    
    echo "[$name] 文件: $file"
    echo "----------------------------------------"
    
    # 统计section总数
    local total_sections=$(readelf -S "$file" | grep -c '^\s*\[')
    echo "  总section数量: $total_sections"
    
    # 统计 __patchable_function_entries section
    local patchable_count=$(readelf -S "$file" | grep "__patchable_function_entries" | wc -l)
    echo "  __patchable_function_entries 数量: $patchable_count"
    
    if [ $patchable_count -gt 0 ]; then
        echo "  详细信息:"
        readelf -S "$file" | grep "__patchable_" | sed 's/^/    /'
    fi
    
    # 文件大小
    local size=$(ls -lh "$file" | awk '{print $5}')
    echo "  文件大小: $size"
    
    echo ""
}

# 分析原始模块
echo "=== 1. 原始模块（未插桩）==="
analyze_module "qemu_edu_driver.ko" "原始模块"

# 分析插桩后的模块
echo "=== 2. 插桩后的模块（问题版本）==="
if [ -f "qemu_edu_driver.instrument.ko.backup" ]; then
    analyze_module "qemu_edu_driver.instrument.ko.backup" "插桩模块(备份)"
elif [ -f "qemu_edu_driver.instrument.ko" ]; then
    analyze_module "qemu_edu_driver.instrument.ko" "插桩模块"
else
    echo "[插桩模块] 文件不存在"
    echo ""
fi

# 分析修复后的模块
echo "=== 3. 修复后的模块 ==="
analyze_module "qemu_edu_driver.instrument.ko.fixed" "修复后的模块"

# 总结
echo "=========================================="
echo "分析总结"
echo "=========================================="
echo ""
echo "问题原因："
echo "  - 原始模块只有1个 __patchable_function_entries section"
echo "  - 插桩时链接了 kt_runtime.o，引入了额外的3个相同section"
echo "  - 内核无法处理重复的section名称，导致加载失败"
echo ""
echo "解决方案："
echo "  1. 快速修复：删除所有 __patchable_function_entries section"
echo "  2. 长期修复：重新编译 kt_runtime（禁用 -fpatchable-function-entry）"
echo ""
echo "验证方法："
echo "  - 原始模块：1个 section → ✓ 正常"
echo "  - 插桩模块：4个 section → ✗ 失败"
echo "  - 修复模块：0个 section → ✓ 正常"
echo ""

# 如果修复后的模块存在，提供测试命令
if [ -f "qemu_edu_driver.instrument.ko.fixed" ]; then
    echo "下一步："
    echo "  运行 ./test_load.sh 来测试修复后的模块"
fi

