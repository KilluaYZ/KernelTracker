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

export KERNEL_DIR=/root/linux_debug_template_6_10/share/v6.10/

mprint info 1 "插桩..."

export SPDLOG_LEVEL=debug

mprint info 2 "插桩taint版本..."

$kerneltracker instrument-bc \
  --enable-taint \
  -i amdgpu.ko.bc \
  -o amdgpu.ko.instrument.bc \
  --abilist=taint_rules.txt

