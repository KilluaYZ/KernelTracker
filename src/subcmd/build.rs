use anyhow::{Context, Result};
use log::{debug, info, warn};
use std::fs;
use std::process::{Command, ExitStatus};
use crate::subcmd::utils::execute_command_with_debug;

// 共享的函数库
pub fn handle_build_cmd(
    llvm_compiler: &String,
    wllvm_bc_store: &String,
    wllvm_artifact_store: &String,
    build_args: &Vec<String>,
) -> Result<()> {
    // 创建目录（如果不存在）
    if let Err(e) = fs::create_dir_all(&wllvm_bc_store) {
        warn!("无法创建 {} 目录: {}", &wllvm_bc_store, e);
    }

    if let Err(e) = fs::create_dir_all(&wllvm_artifact_store) {
        warn!("无法创建 {} 目录: {}", &wllvm_artifact_store, e);
    }

    info!("已创建 wllvm 所需目录: {}", &wllvm_bc_store);
    info!("已创建 wllvm 所需目录: {}", &wllvm_artifact_store);

    let mut build_cmd = Command::new(&build_args[0]);
    build_cmd
        .args(&build_args[1..])
        .args(["LLVM=1", "CC=wllvm", "CXX=wllvm++", "CFLAGS_KERNEL=-mcmodel=kernel"]) // 使用LLVM编译内核模块时候需要指定LLVM=1
        .env("CC", "wllvm") // 定义环境变量
        .env("CXX", "wllvm++")
        .env("LLVM_COMPILER", &llvm_compiler)
        .env("WLLVM_BC_STORE", &wllvm_bc_store) // 设置 bitcode 存储路径
        .env("WLLVM_ARTIFACT_STORE", &wllvm_artifact_store); // 设置 artifact 存储路径

    let build_status = execute_command_with_debug(build_cmd, "内核构建");
    
    match build_status {
        Err(e) => {
            return Err(anyhow::anyhow!("build 命令执行失败")).context(e);
        }
        _ => {}
    };

    info!("编译构建完成");
    Ok(())
}
