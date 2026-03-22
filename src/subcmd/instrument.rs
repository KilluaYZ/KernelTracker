use crate::subcmd::extract_bc::*;
use crate::subcmd::utils::*;
use anyhow::{Context, Error, Result};
use clap::Subcommand;
use log::{error, info, warn};
use std::collections::HashMap;
use std::env;
use std::fmt;
use std::fmt::format;
use std::fs;
use std::io::pipe;
use std::path::Path;
use std::process::Command;

#[derive(Clone, Debug)]
pub struct Pass {
    pub enable: bool,
    pub name: Option<String>,
    pub path: Option<String>,
    pub ext_args: Vec<(String, String)>,
    pub ext_env: HashMap<String, String>,
    pub input_file: Option<String>,
    pub output_file: Option<String>,
}

impl Pass {
    pub fn new() -> Self {
        Pass {
            enable: true,
            name: None,
            path: None,
            input_file: None,
            output_file: None,
            ext_args: Vec::new(),
            ext_env: HashMap::new(),
        }
    }
}

impl fmt::Display for Pass {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        writeln!(f, "Pass信息:")?;
        writeln!(f, "  名称: {}", self.name.as_deref().unwrap_or("未设置"))?;
        writeln!(f, "  路径: {}", self.path.as_deref().unwrap_or("未设置"))?;
        writeln!(f, "  启用: {}", self.enable)?;

        if !self.ext_args.is_empty() {
            writeln!(f, "  额外参数:")?;
            for (key, value) in &self.ext_args {
                writeln!(f, "    {}: {}", key, value)?;
            }
        }

        if !self.ext_env.is_empty() {
            writeln!(f, "  环境变量:")?;
            for (key, value) in &self.ext_env {
                writeln!(f, "    {}: {}", key, value)?;
            }
        }

        Ok(())
    }
}

#[derive(Clone, Debug)]
pub struct PipeLine {
    pub pass_list: Vec<Pass>,
    pub input_file: String,
    pub output_file: String,
}

impl PipeLine {
    pub fn new(input_file: String, output_file: String) -> Self {
        PipeLine {
            pass_list: vec![],
            input_file,
            output_file,
        }
    }

    pub fn add(&mut self, pass: Pass) -> Result<()> {
        self.pass_list.push(pass);
        Ok(())
    }

    pub fn pre_execute(&mut self) -> Result<()> {
        // 在正式执行之前，为每一个 pass 指定 input 和 output 路径
        let mut idx = 0;
        let mut last_output = String::new();
        for pass in self.pass_list.iter_mut() {
            if idx == 0 {
                pass.input_file = Some(self.input_file.clone());
            } else {
                pass.input_file = Some(last_output);
            }
            last_output = String::from(format!(
                "{}.{}.{}.bc",
                &self.input_file,
                &idx,
                &pass.name.as_ref().unwrap()
            ));
            pass.output_file = Some(last_output.clone());
            idx += 1;
        }

        if let Some(last_pass) = self.pass_list.last_mut() {
            last_pass.output_file = Some(self.output_file.clone());
        }

        info!("pre_execute完成：{:?}", &self.pass_list);

        Ok(())
    }

    pub fn execute(&mut self) -> Result<()> {
        self.pre_execute()?;
        for pass in &self.pass_list {
            match self.execute_one(pass) {
                Ok(_) => {}
                Err(e) => {
                    error!(
                        "pass: {} 执行出错: {}",
                        pass.name.as_ref().unwrap_or(&String::from("None")),
                        e
                    );
                }
            }
        }
        Ok(())
    }

    pub fn len(&self) -> usize {
        self.pass_list.len()
    }

    pub fn execute_one(&self, pass: &Pass) -> Result<()> {
        let pass_path = match &pass.path {
            Some(v) => v.clone(),
            None => {
                return Err(anyhow::anyhow!("instrument命令执行出错")).context(format!(
                    "pass: {} 对应的路径为None",
                    pass.name.as_ref().unwrap_or(&String::from("None"))
                ));
            }
        };

        let input_file = match &pass.input_file {
            Some(v) => v.clone(),
            None => {
                return Err(anyhow::anyhow!("instrument命令执行出错")).context(format!(
                    "pass: {} 的输入文件为None",
                    pass.name.as_ref().unwrap_or(&String::from("None"))
                ));
            }
        };

        let output_file = match &pass.output_file {
            Some(v) => v.clone(),
            None => {
                return Err(anyhow::anyhow!("instrument命令执行出错")).context(format!(
                    "pass: {} 的输出文件为None",
                    pass.name.as_ref().unwrap_or(&String::from("None"))
                ));
            }
        };

        info!(
            "\n========= 正在执行 pass ========= \n {} \n===================",
            pass
        );

        let cmd_status = Command::new("opt")
            .arg("-load-pass-plugin")
            .arg(pass_path.clone())
            .arg(String::from(format!(
                "-passes={}",
                pass.name.as_ref().unwrap_or(&String::from(""))
            )))
            .args(pass.ext_args.iter().map(|(k, v)| format!("{}={}", k, v)))
            .arg(input_file)
            .arg("-o")
            .arg(output_file)
            .envs(&pass.ext_env)
            .status();

        match cmd_status {
            Ok(_) => {}
            Err(e) => {
                return Err(anyhow::anyhow!("instrument命令执行出错"))
                    .context("opt 插桩过程失败")
                    .context(format!("错误：{}", e));
            }
        }
        Ok(())
    }
}

pub fn __instrument_bc(input_file: &String, output_file: &String, ctx: Ctx) -> Result<()> {
    info!("正在执行插桩 bitcode， ctx = {:?}", &ctx);
    let mut pipeline = PipeLine::new(input_file.clone(), output_file.clone());
    if ctx.enable_force_exec {
        // 加入强制执行 pass
        let mut force_exec_pass = Pass::new();
        force_exec_pass.name = Some(String::from("force-execution"));
        force_exec_pass.enable = true;
        force_exec_pass.path = Some(String::from(format!(
            "{}/install/lib/libForceExecutionPass.so",
            &ctx.root_dir.as_ref().unwrap()
        )));
        force_exec_pass.ext_env.insert(
            String::from("FORCE_EXECUTION_RULE_FILE_PATH"),
            ctx.force_exec_rule_path
                .unwrap_or(String::from("force_execution_rules.json")),
        );

        pipeline.add(force_exec_pass)?;
    }

    // 加入污点分析 pass
    if ctx.enable_taint {
        // 添加 TaintFlowPass
        let mut taint_flow_pass = Pass::new();
        taint_flow_pass.name = Some(String::from("taint-flow"));
        taint_flow_pass.enable = true;
        taint_flow_pass.path = Some(String::from(format!(
            "{}/install/lib/libTaintFlowSanitizerPass.so",
            &ctx.root_dir.as_ref().unwrap()
        )));

        if ctx.enable_implicit_data_flow {
            taint_flow_pass
                .ext_args
                .push((String::from("-tfsan-implicit-data-flow"), String::from("1")));
        }

        if let Some(abilist) = &ctx.abilist {
            for file in abilist.split(',') {
                taint_flow_pass
                    .ext_args
                    .push((String::from("-tfsan-abilist"), String::from(file.trim())));
            }
        }
        
        pipeline.add(taint_flow_pass)?;
    }

    // 执行所有的 passes
    info!("====================================");
    info!("passes数: {}", pipeline.len());
    info!("======== 开始执行所有的 passes ========");
    pipeline.execute()?;
    info!("======== 所有的 passes 执行完毕 ========");
    Ok(())
}

fn __post_instrument_bc(ctx: &Ctx, target: &String) -> Result<()> {
    info!("正在执行后置处理， target = {:?}", target);
    // 现在target已经是插桩后的二进制或者可重定位二进制对象
    // 我们需要对target进行一些后置处理
    // 1. 删除所有 __patchable_function_entries section
    info!("正在删除所有 __patchable_function_entries section");
    let mut cmd = Command::new("objcopy");
    cmd.arg("-R")
        .arg("__patchable_function_entries")
        .arg(target)
        .arg(target);
    let result = cmd.status();
    if let Err(e) = result {
        return Err(anyhow::anyhow!("__post_instrument_bc执行失败")).context(e);
    }
    info!("后置处理完成!");
    Ok(())
}

pub fn __instrument_bin(input: String, output: Option<String>, ctx: Ctx) -> Result<()> {
    let output_bc = match output.clone() {
        Some(v) => String::from(format!("{}.bc", v)),
        None => String::from(format!("{}.instrument.bc", input)),
    };

    let output_target = match output.clone() {
        Some(v) => v.clone(),
        None => String::from(format!("{}.instrument", input)),
    };

    let input_target = input.clone();
    let input_bc = String::from(format!("{}.bc", &input));

    // step1：从二进制中提取出 bitcode
    __extract_bc_from_bin(&input_target, &input_bc)?;

    // step2：对提取出的 bitcode 进行插桩
    __instrument_bc(&input_bc, &output_bc, ctx.clone())?;

    // step3: 将插桩后的 bitcode 编译成二进制或者可重定位二进制对象
    match ctx.build_target_type.clone() {
        BuildTargetType::BINARY => {
            __convert_bc_into_bin(&output_bc, &output_target, &ctx)?;
        }
        BuildTargetType::REDIRECT_OBJECT => {
            __convert_bc_into_redirect_object(&output_bc, &output_target, &ctx)?;
        }
        _ => {
            return Err(anyhow::anyhow!("instrument命令执行出错")).context(format!(
                "在将 bitcode 转为二进制时出现错误，不支持的build_target类型"
            ));
        }
    };

    // 在插桩并且编译回二进制之后，需要进行一下后置处理
    __post_instrument_bc(&ctx, &output_target)?;

    Ok(())
}

pub fn handle_instrument_bc_cmd(
    input: &String,
    output: &Option<String>,
    force_exec_rules_file: &Option<String>,
    enable_taint: &bool,
    enable_implicit_data_flow: &bool,
    abilist: &Option<String>,
) -> Result<()> {
    let output_file = match output {
        Some(v) => v.clone(),
        None => String::from(format!("{}.instrument.bc", input)),
    };

    let mut ctx = Ctx::new()?;
    if let Some(rule_path) = force_exec_rules_file {
        ctx.enable_force_exec = true;
        ctx.force_exec_rule_path = Some(rule_path.clone());
    }
    ctx.enable_taint = *enable_taint;
    ctx.enable_implicit_data_flow = *enable_implicit_data_flow;
    ctx.abilist = abilist.clone();

    __instrument_bc(input, &output_file, ctx)?;

    Ok(())
}

pub fn handle_instrument_target_cmd(
    input: &String,
    output: &Option<String>,
    force_exec_rules_file: &Option<String>,
    enable_taint: &bool,
    build_target: &String,
    enable_implicit_data_flow: &bool,
    abilist: &Option<String>,
) -> Result<()> {
    let mut ctx = Ctx::new()?;
    if let Some(rule_path) = force_exec_rules_file {
        ctx.enable_force_exec = true;
        ctx.force_exec_rule_path = Some(rule_path.clone());
    }
    ctx.enable_taint = *enable_taint;
    ctx.enable_implicit_data_flow = *enable_implicit_data_flow;
    ctx.abilist = abilist.clone();

    if build_target == "bin" {
        ctx.build_target_type = BuildTargetType::BINARY
    } else if build_target == "obj" {
        ctx.build_target_type = BuildTargetType::REDIRECT_OBJECT
    }

    __instrument_bin(input.clone(), output.clone(), ctx)?;

    Ok(())
}
