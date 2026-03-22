#!/bin/bash
# set -x
set -eo pipefail
# 检查 RFUZZER_DIR 环境变量是否设置
if [ -z "$RFUZZER_DIR" ]; then
  echo "[ERROR] RFUZZER_DIR环境变量未设置"
  echo "请先设置RFUZZER_DIR环境变量指向RFuzzer目录（绝对路径）"
  return 1
fi

# 检查 KERNEL_DIR 环境变量是否设置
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

mprint info 0 "清理目录"

if [ -f "pcnet32.instrument.ko" ]; then
  rm pcnet32.instrument.ko
fi
if [ -f "pcnet32.instrument.ko.bc" ]; then
  rm pcnet32.instrument.ko.bc
fi
if [ -f "pcnet32.instrument.ko.ll" ]; then
  rm pcnet32.instrument.ko.ll
fi
if [ -f "pcnet32.ko.bc" ]; then
  rm pcnet32.ko.bc
fi
if [ -f "pcnet32.ko.ll" ]; then
  rm pcnet32.ko.ll
fi

mprint info 0 "复制 pcnet.ko 到当前目录..."

PCNET32_PATH=$KERNEL_DIR/drivers/net/ethernet/amd/pcnet32.ko

if [ -f $PCNET32_PATH ]; then
  cp $PCNET32_PATH .
else
  mprint error 1 "pcnet.ko 不存在, 请先使用 kerneltracker 编译内核 pcnet32 驱动模块"
  return 1
fi

mprint info 1 "插桩..."

export SPDLOG_LEVEL=debug

mprint info 2 "插桩taint版本..."

COMMON_ABILIST=$RFUZZER_DIR/analyser/taint_analyser/kerneltracker/llvm/custom_abi/tfsan_abilist.txt

$kerneltracker instrument-target \
  --enable-taint \
  -i pcnet32.ko \
  -o pcnet32.instrument.ko \
  --build-target obj \
  --abilist=$COMMON_ABILIST,taint_rules.txt

mprint info 2 "生成ll代码"

mprint info 3 "生成插桩后的 ll 代码"

llvm-dis pcnet32.instrument.ko.bc -o pcnet32.instrument.ko.ll

mprint info 3 "生成插桩前的 ll 代码"

llvm-dis pcnet32.ko.bc -o pcnet32.ko.ll


