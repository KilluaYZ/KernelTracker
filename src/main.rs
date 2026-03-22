use clap::{Parser, Subcommand};
mod subcmd;
use anyhow::{Context, Error, Result};

/// Simple program to demonstrate subcommands
#[derive(Parser, Debug)]
#[command(version, about, long_about = None)]
struct Cli {
    /// 输出调试日志
    #[arg(short, long, action = clap::ArgAction::SetTrue)]
    debug: bool,

    /// Subcommand to execute
    #[command(subcommand)]
    command: Option<Commands>,
}

#[derive(Subcommand, Debug)]
enum Commands {
    /// 将项目编译为LLVM BitCode和二进制文件
    Build {
        /// 指定LLVM_COMPILER，为 wllvm 指定要使用的 clang 路径
        #[arg(long, default_value_t = String::from("clang"))]
        llvm_compiler: String,

        /// 指定WLLVM_BC_STORE，为 wllvm 指定存放 bitcode 的路径
        #[arg(long, default_value_t = String::from("/tmp/project_bitcode"))]
        wllvm_bc_store: String,

        /// 指定WLLVM_ARTIFACT_STORE，为 wllvm 指定存放 artifact 的路径
        #[arg(long, default_value_t = String::from("/tmp/artifact_store"))]
        wllvm_artifact_store: String,

        /// 编译命令及参数 (e.g., "make", "ninja -j")
        #[arg(trailing_var_arg = true)]
        build_args: Vec<String>,
    },
    // 将二进制文件转换为LLVM BitCode
    ExtractBc {
        /// 指定 bitcode 输出的路径
        #[arg(short, long)]
        input: String,

        /// 指定 bitcode 输出的路径
        #[arg(short, long)]
        output: Option<String>,
    },
    // 对LLVM BitCode 进行插桩
    InstrumentBc {
        /// 指定待插桩文件的路径
        #[arg(short, long)]
        input: String,

        /// 指定插桩后文件输出的路径
        #[arg(short, long)]
        output: Option<String>,

        /// 指定强制执行规则文件路径
        #[arg(long)]
        force_exec_rules_file: Option<String>,

        /// 是否开启污点分析
        #[arg(long, action = clap::ArgAction::SetTrue)]
        enable_taint: bool,

        /// 是否开启隐式数据流分析
        #[arg(long, action = clap::ArgAction::SetTrue)]
        enable_implicit_data_flow: bool,

        /// 指定abilist路径，可以指定多个路径用逗号(,)分割
        #[arg(long)]
        abilist: Option<String>,
    },

    InstrumentTarget {
        /// 指定待插桩文件的路径
        #[arg(short, long)]
        input: String,

        /// 指定插桩后文件输出的路径
        #[arg(short, long)]
        output: Option<String>,

        /// 指定强制执行规则文件路径
        #[arg(long)]
        force_exec_rules_file: Option<String>,

        /// 是否开启污点分析
        #[arg(long, action = clap::ArgAction::SetTrue)]
        enable_taint: bool,

        /// 指定插桩编译的结果[bin, obj]
        #[arg(long, default_value_t = String::from("bin"))]
        build_target: String,

        /// 是否开启隐式数据流分析
        #[arg(long, action = clap::ArgAction::SetTrue)]
        enable_implicit_data_flow: bool,

        /// 指定abilist路径，可以指定多个路径用逗号(,)分割
        #[arg(long)]
        abilist: Option<String>,
    },
}

fn main() -> anyhow::Result<()> {
    let cli = Cli::parse();

    // 根据 --debug 参数设置日志级别
    let log_level = if cli.debug { "debug" } else { "info" };
    env_logger::Builder::from_env(env_logger::Env::default().default_filter_or(log_level)).init();

    // 设置环境变量以启用 backtrace
    unsafe {
        std::env::set_var("RUST_BACKTRACE", "1");
    }

    match &cli.command {
        Some(Commands::Build {
            llvm_compiler,
            wllvm_bc_store,
            wllvm_artifact_store,
            build_args,
        }) => subcmd::build::handle_build_cmd(
            llvm_compiler,
            wllvm_bc_store,
            wllvm_artifact_store,
            build_args,
        )?,
        Some(Commands::ExtractBc { input, output }) => {
            subcmd::extract_bc::handle_extract_bc_cmd(input, output)?
        }
        Some(Commands::InstrumentBc {
            input,
            output,
            force_exec_rules_file,
            enable_taint,
            enable_implicit_data_flow,
            abilist
        }) => subcmd::instrument::handle_instrument_bc_cmd(
            input,
            output,
            force_exec_rules_file,
            enable_taint,
            enable_implicit_data_flow,
            abilist
        )?,
        Some(Commands::InstrumentTarget {
            input,
            output,
            force_exec_rules_file,
            enable_taint,
            build_target,
            enable_implicit_data_flow,
            abilist
        }) => subcmd::instrument::handle_instrument_target_cmd(
            input,
            output,
            force_exec_rules_file,
            enable_taint,
            build_target,
            enable_implicit_data_flow,
            abilist
        )?,
        None => {
            println!("请添加--help查看帮助信息");
        }
    }
    Ok(())
}
