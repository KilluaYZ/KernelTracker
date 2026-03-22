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
# export LLVM_DIR=$LLVM21_DIR
# export PATH=$LLVM_DIR/bin:$PATH 
# export LD_LIBRARY_PATH=$LLVM_DIR/lib:$LD_LIBRARY_PATH

# export LLVM_DIR=$(llvm-config --prefix)
# export LD_LIBRARY_PATH=$(llvm-config --libdir):$LD_LIBRARY_PATH
# export CC=$LLVM_DIR/bin/clang
# export CXX=$LLVM_DIR/bin/clang++
kerneltracker=$RFUZZER_DIR/analyser/taint_analyser/kerneltracker/target/debug/kerneltracker

mprint info 0 "kerneltracker 版本:"
$kerneltracker --version

mprint info 0 "LLVM版本:"
clang --version

# 检查 output 目录是否存在，如果存在则删除
if [ -d "output" ]; then 
    mprint warn 1 "output目录存在，正在删除..."
    rm -r output
fi 

mprint info 0 "使用makeup.py生成程序"

./makeup.py > /dev/null

mprint info 0 "复制Makefile到output目录"

cp makefile ./output/ 

# POLYTRACKER_INSTALL_DIR=$POLYTRACKER_DIR/install
# export DFSAN_FILENAME_ARCH=x86_64
# export COMPILER_DIR=$POLYTRACKER_INSTALL_DIR/share/polytracker
# export DFSAN_LIB_PATH=$POLYTRACKER_INSTALL_DIR/lib/linux/libclang_rt.dfsan-${DFSAN_FILENAME_ARCH}.a
# export WLLVM_ARTIFACT_STORE=/tmp/artiface_store
# export CXX_LIB_PATH=$LLVM_DIR/
# export DFSAN_OPTIONS="strict_data_dependencies=0"
# export WLLVM_BC_STORE=/tmp/project_bitcode


# if [ -d $WLLVM_ARTIFACT_STORE ]; then 
#     mprint warn 1 "$WLLVM_ARTIFACT_STORE 目录存在，正在删除..."
#     rm -r $WLLVM_ARTIFACT_STORE
# fi 

# if [ -d $WLLVM_BC_STORE ]; then
#     mprint warn 1 "$WLLVM_BC_STORE 目录存在，正在删除..."
#     rm -r $WLLVM_BC_STORE
# fi 

# mkdir -p $WLLVM_ARTIFACT_STORE
# mkdir -p $WLLVM_BC_STORE

pushd output 

mprint info 0 "构建程序"

mprint info 1 "编译..."

$kerneltracker build --llvm-compiler=clang make -j

mprint info 1 "获取bitcode..."

$kerneltracker extract-bc -i main

mprint info 1 "插桩..."

export SPDLOG_LEVEL=debug
# $kerneltracker instrument-bc --force-exec-rules-file=../force_execution_rules.json -i main.bc
# mprint info 2 "插桩跳过函数版本..."

# $kerneltracker instrument-target --force-exec-rules-file=../rule_skip_func.json -i main -o main_skip_func

# mprint info 2 "插桩跳过分支版本..."

# $kerneltracker instrument-target --force-exec-rules-file=../rule_skip_cond.json -i main -o main_skip_cond

mprint info 2 "插桩taint版本..."

$kerneltracker instrument-target --enable-taint --enable-implicit-data-flow --taint-entry-function=main -i main -o main_taint --build-target obj

popd 