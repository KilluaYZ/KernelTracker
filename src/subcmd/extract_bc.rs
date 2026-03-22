use crate::subcmd::utils::*;
use anyhow::{Context, Result};
use log::{debug, info, warn};
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

pub fn __extract_bc_from_bin(input_file: &String, output_file: &String) -> Result<()> {
    let result = Command::new("extract-bc")
        .arg("-o")
        .arg(output_file)
        .arg(input_file)
        .status();

    match result {
        Err(e) => {
            return Err(anyhow::anyhow!("extract-bc命令执行失败")).context(e);
        }
        Ok(status) => {
            // 检查命令是否成功执行（退出码为0）
            if !status.success() {
                return Err(anyhow::anyhow!(
                    "extract-bc命令执行失败，退出码: {:?}",
                    status.code()
                ));
            }
        }
    }

    // 检查输出文件是否生成
    if !Path::new(output_file).exists() {
        return Err(anyhow::anyhow!(
            "extract-bc命令执行完成但未生成输出文件: {}",
            output_file
        ));
    }

    // 检查输出文件是否为空
    if let Ok(metadata) = fs::metadata(output_file) {
        if metadata.len() == 0 {
            return Err(anyhow::anyhow!(
                "extract-bc生成的输出文件为空: {}",
                output_file
            ));
        }
    }

    debug!("成功生成bitcode文件: {}", output_file);
    Ok(())
}

fn __convert_bc_into_binary(
    ctx: &Ctx,
    input: &String,
    output: &String,
    extra_args: &Vec<String>,
) -> Result<()> {
    // 获取kerneltracker项目根目录下的kt_runtime.o路径
    let kt_runtime_path =
        PathBuf::from(ctx.root_dir.as_ref().unwrap()).join("install/lib/taint/kt_runtime.o");

    debug!("使用kt_runtime.o路径: {:?}", kt_runtime_path);

    let mut cmd = Command::new("clang");

    cmd.args(extra_args)
        .args(["-Wl,--allow-multiple-definition", "-o", output, input]);

    // 如果kt_runtime.o存在，则添加到链接命令中
    if kt_runtime_path.exists() {
        info!("链接kt_runtime.o: {:?}", kt_runtime_path);
        cmd.arg(kt_runtime_path.to_str().unwrap());
    } else {
        warn!("kt_runtime.o不存在: {:?}", kt_runtime_path);
    }

    let result = cmd.status();
    if let Err(e) = result {
        return Err(anyhow::anyhow!("__convert_bc_into_bin执行失败")).context(e);
    }
    Ok(())
}

pub fn __convert_bc_into_bin(input: &String, output: &String, ctx: &Ctx) -> Result<()> {
    __convert_bc_into_binary(ctx, input, output, &vec![])
}

pub fn __convert_bc_into_redirect_object(input: &String, output: &String, ctx: &Ctx) -> Result<()> {
    __convert_bc_into_binary(ctx, input, output, &vec![String::from("-r")])
}

pub fn handle_extract_bc_cmd(input: &String, output: &Option<String>) -> Result<()> {
    let output_file = match output {
        Some(v) => v.clone(),
        None => String::from(format!("{}.bc", input)),
    };

    // 首先尝试从二进制文件中提取bitcode
    info!("尝试从二进制文件提取bitcode: {}", input);

    let extract_result = __extract_bc_from_bin(input, &output_file);

    match extract_result {
        Ok(_) => {
            info!("成功从二进制文件提取bitcode");
            return Ok(());
        }
        Err(e) => {
            warn!("从二进制文件提取bitcode失败: {}", e);
            return Err(anyhow::anyhow!(
                "无法从二进制文件提取bitcode，也未在存储目录中找到对应的bitcode文件。\n\
                请确保:\n\
                1. 使用wllvm编译了目标文件\n\
                2. WLLVM_BC_STORE环境变量设置正确\n\
                3. bitcode存储目录存在且包含相关文件"
            ));
        }
    }
}
