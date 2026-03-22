use std::process::{Command, ExitStatus};
use log::{debug, info, warn};
use anyhow::{Context, Error, Result};

/// 通用的Command debug打印函数
/// 打印Command的详细信息，包括程序名、参数、环境变量等
pub fn debug_print_command(cmd: &Command, command_name: &str) {
    debug!("=== {} 命令执行信息 ===", command_name);
    debug!("  程序: {:?}", cmd.get_program());
    debug!("  参数: {:?}", cmd.get_args().collect::<Vec<_>>());
    debug!("  环境变量:");
    for (key, value) in cmd.get_envs() {
        match value {
            Some(v) => debug!("    {:?}={:?}", key, v),
            None => debug!("    {:?}=None", key),
        }
    }
    debug!("  工作目录: {:?}", cmd.get_current_dir());
    debug!("================================");
}

/// 通用的Command执行结果debug打印函数
/// 打印Command执行的结果信息
pub fn debug_print_command_result(result: &Result<ExitStatus, std::io::Error>, command_name: &str) {
    match result {
        Ok(status) => {
            debug!("=== {} 执行结果 ===", command_name);
            debug!("  状态: {:?}", status);
            if status.success() {
                debug!("  结果: 执行成功");
            } else {
                debug!("  结果: 执行失败，退出码: {:?}", status.code());
            }
            debug!("================================");
        }
        Err(e) => {
            debug!("=== {} 执行错误 ===", command_name);
            debug!("  错误: {:?}", e);
            debug!("================================");
        }
    }
}

/// 通用的Command执行函数
/// 执行Command并自动打印debug信息
pub fn execute_command_with_debug(mut cmd: Command, command_name: &str) -> Result<ExitStatus, std::io::Error> {
    debug_print_command(&cmd, command_name);
    let result = cmd.status();
    debug_print_command_result(&result, command_name);
    result
}

#[derive(Debug, PartialEq, Clone)]
pub enum BuildTargetType {
    NONE,
    BINARY,
    REDIRECT_OBJECT,
    BC,
    LL,
}

#[derive(Debug, Clone)]
pub struct Ctx {
    pub rfuzzer_dir: Option<String>,
    pub root_dir: Option<String>,
    pub force_exec_rule_path: Option<String>,
    pub enable_force_exec: bool,
    pub enable_taint: bool,
    pub taint_entry_function: Option<String>,
    pub build_target_type: BuildTargetType,
    pub enable_implicit_data_flow: bool,
    pub abilist: Option<String>,
}

impl Ctx {
    pub fn new() -> Result<Self> {
        let rfuzzer_dir = match std::env::var("RFUZZER_DIR") {
            Ok(v) => v,
            Err(e) => {
                return Err(anyhow::anyhow!("instrument命令执行出错"))
                    .context("环境变量RFUZZER_DIR未被设置")
                    .context(format!("错误：{}", e));
            }
        };

        Ok(Ctx {
            rfuzzer_dir: Some(rfuzzer_dir.clone()),
            root_dir: Some(String::from(format!(
                "{}/analyser/taint_analyser/kerneltracker/",
                rfuzzer_dir.clone()
            ))),
            force_exec_rule_path: None,
            enable_force_exec: false,
            enable_taint: false,
            build_target_type: BuildTargetType::NONE,
            taint_entry_function: None,
            enable_implicit_data_flow: false,
            abilist: None,
        })
    }
}