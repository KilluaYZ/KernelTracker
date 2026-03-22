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

mprint info 0 "构建程序"

mprint info 1 "编译..."

make clean

$kerneltracker build --llvm-compiler=clang make -j

mprint info 1 "获取bitcode..."

$kerneltracker extract-bc -i unit_test

mprint info 1 "插桩..."

export SPDLOG_LEVEL=debug

mprint info 2 "插桩taint版本..."

$kerneltracker instrument-target --enable-taint --taint-entry-function=main --enable-implicit-data-flow -i unit_test -o unit_test_taint --build-target obj