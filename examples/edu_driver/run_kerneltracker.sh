#!/bin/bash
# set -x
set -eo pipefail
# 检查RFUZZER_DIR环境变量是否设置
if [ -z "$RFUZZER_DIR" ]; then
  echo "[ERROR] RFUZZER_DIR环境变量未设置"
  echo "请先设置RFUZZER_DIR环境变量指向RFuzzer目录（绝对路径）"
  return 1
fi

source $RFUZZER_DIR/scripts/common.sh

# ======================================================
# 以上是RFuzzer所有脚本共同的部分，一下是该脚本的具体实现
# ======================================================
kerneltracker=$RFUZZER_DIR/analyser/taint_analyser/kerneltracker/target/debug/kerneltracker

mprint info 0 "kerneltracker 版本:"
$kerneltracker --version

mprint info 0 "LLVM版本:"
clang --version

mprint info 0 "构建程序edu_drivers"

export KERNEL_DIR=/root/linux_debug_template_6_10/share/linux-6.17/

mprint info 1 "编译..."

mprint info 2 "清理..."
make clean

mprint info 2 "构建..."
$kerneltracker -d build --llvm-compiler=clang make LLVM=1 -j

mprint info 1 "获取bitcode..."

$kerneltracker extract-bc -i qemu_edu_driver.ko

mprint info 1 "插桩..."

export SPDLOG_LEVEL=debug

mprint info 2 "插桩taint版本..."

COMMON_ABILIST=$RFUZZER_DIR/analyser/taint_analyser/kerneltracker/llvm/custom_abi/tfsan_abilist.txt

$kerneltracker instrument-target \
  --enable-taint \
  -i qemu_edu_driver.ko \
  -o qemu_edu_driver.instrument.ko \
  --build-target obj \
  --abilist=$COMMON_ABILIST,taint_rules.txt
  # --enable-implicit-data-flow 

mprint info 1 "验证结果..."

mprint info 2 "生成插桩后的 ll 代码"

llvm-dis qemu_edu_driver.instrument.ko.bc -o qemu_edu_driver.instrument.ll