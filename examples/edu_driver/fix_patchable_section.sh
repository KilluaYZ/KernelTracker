#!/bin/bash
# 修复 patchable_function_entries section 重复问题
set -eo pipefail

if [ -z "$RFUZZER_DIR" ]; then
    echo "[ERROR] RFUZZER_DIR环境变量未设置"
    echo "请先设置RFUZZER_DIR环境变量指向RFuzzer目录（绝对路径）"
    exit 1
fi

source $RFUZZER_DIR/scripts/common.sh

KERNELTRACKER_DIR=$RFUZZER_DIR/analyser/taint_analyser/kerneltracker
export KERNEL_DIR=/root/linux_debug_template_6_10/share/linux-6.17/

mprint info 0 "修复 __patchable_function_entries 重复section问题"

mprint info 1 "步骤1: 重新编译 kt_runtime (已禁用 patchable-function-entry)"
cd $KERNELTRACKER_DIR/llvm/src/taint
make clean
make KERNEL_DIR=$KERNEL_DIR objects

mprint info 1 "步骤2: 重新安装 kt_runtime"
cd $KERNELTRACKER_DIR/llvm
if [ -d build ]; then
    rm -rf build
fi
mkdir -p build
cd build
meson setup .. --prefix=$KERNELTRACKER_DIR/install -Dlinux_dir=$KERNEL_DIR
meson compile
meson install

mprint info 1 "步骤3: 重新编译和插桩 edu_driver"
cd $KERNELTRACKER_DIR/examples/edu_driver

# 清理
make clean
rm -f qemu_edu_driver.ko.bc qemu_edu_driver.instrument.ko

# 编译
kerneltracker=$KERNELTRACKER_DIR/target/debug/kerneltracker
$kerneltracker -d build --llvm-compiler=clang make LLVM=1 -j

# 提取bitcode
$kerneltracker extract-bc -i qemu_edu_driver.ko

# 插桩
export SPDLOG_LEVEL=debug
$kerneltracker instrument-target \
  --enable-taint \
  -i qemu_edu_driver.ko \
  -o qemu_edu_driver.instrument.ko \
  --build-target obj \
  --abilist=taint_rules.txt

mprint info 1 "步骤4: 验证结果"
echo "原始模块的 __patchable_function_entries section 数量:"
readelf -S qemu_edu_driver.ko | grep -c "__patchable_" || echo "0"

echo "插桩后模块的 __patchable_function_entries section 数量:"
readelf -S qemu_edu_driver.instrument.ko | grep -c "__patchable_" || echo "0"

mprint info 0 "修复完成！现在可以尝试加载模块: sudo insmod qemu_edu_driver.instrument.ko"

