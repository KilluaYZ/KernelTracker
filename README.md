# KernelTracker

面向 **Linux 驱动分析** 的工具链：基于 **LLVM** 做**选择性编译期插桩**，在 QEMU（**ivshmem**）环境下支持从输入源到驱动内**关键变量 / 约束**的**污点传播追踪**与**来源定位**。

## 技术栈

| 层次 | 技术 |
|------|------|
| 工具链 / CLI | Rust（`clap` 子命令） |
| 内核与驱动 | C、Linux Kernel |
| 分析与插桩 | LLVM Pass、Bitcode |
| 运行与通信 | QEMU、ivshmem（Guest 内核态 ↔ Host 用户态） |

## 项目简介

传统全内核**运行时插桩**或 **QEMU TCG** 类动态污点框架（如 DECAF / PANDA）往往带来较高运行开销。本项目将思路调整为：**仅对目标模块做编译期插桩**，配合**运行时轻量追踪**，在保持可分析性的同时控制成本。

工程上通过 **Rust 一体化 CLI** 串联：**内核（或模块）构建** → **Bitcode 提取** → **Pass 插桩** → **目标重编译**；并利用 **ivshmem** 将污点相关数据从 **Guest OS 内核态** 稳定导出到 **Host OS 用户态**，便于自动化分析与流水线集成。

## 亮点

1. **性能取向**  
   由「全内核运行时插桩」转为「特定模块编译期插桩 + 运行时轻量追踪」，相对 QEMU TCG 类动态污点方案，显著降低运行开销。

2. **追踪能力**  
   支持多 **Source** 污点建模（如系统调用参数、硬件寄存器输入），污点可传播至驱动内任意变量与约束，并回溯到**输入字节级**位置，便于漏洞定位与根因分析。

3. **工程落地**  
   Rust CLI 统一编排构建与插桩流程；基于 ivshmem 打通 Guest/Host，实现污点信息稳定导出与后续自动化分析。

## 仓库结构（概览）

```
KernelTracker/
├── src/                 # Rust CLI（build / extract-bc / instrument 等子命令）
├── llvm/                # LLVM Pass 与相关 C/C++ 组件（Meson 构建）
├── examples/            # 示例驱动与说明
└── docs/                # 补充文档
```

更细的说明见各子目录 README（如 `llvm/README.md`、`llvm/src/vishmem_driver/` 下文档）。

## 依赖与环境（概要）

| 组件 | 说明 |
|------|------|
| **Rust** | `cargo` 构建 CLI（根目录 `Cargo.toml`）。 |
| **LLVM / Clang** | 与内核模块编译、`llvm-config`、`opt -load` 加载的 Pass **应为同一套 LLVM**（版本不一致极易链接或 IR 不兼容）。 |
| **构建工具** | `meson`、`ninja`；Pass 工程通过 `llvm-config` 取编译/链接参数。 |
| **C++ 依赖** | `fmt`、`nlohmann_json`（需能被 Meson/`pkg-config` 找到）。 |
| **wllvm** | 提供 `wllvm` / `wllvm++` 以及 **`extract-bc`**，用于在编译内核/模块时保留 Bitcode 并在之后抽取 `.bc`。 |
| **Linux 内核源码** | 构建 `llvm/` 整体工程时 **必须** 通过 `-Dlinux_dir=` 指定内核源码根目录；`llvm/src/taint` 还会用同一 `KERNEL_DIR` 调用内核 Kbuild 生成 `kt_runtime.o`。 |

> `llvm/README.md` 里若仍写有 **spdlog** 等，以本仓库 **`llvm/meson.build` / `meson_options.txt` 为准**（当前为 `fmt` + `nlohmann_json`）。

## 构建 CLI

```bash
cargo build --release
# 可执行文件位于 target/release/kerneltracker
```

## CLI 用法概要

```bash
# 查看帮助
./target/release/kerneltracker --help

# 使用 wllvm 风格环境编译并产出 Bitcode / 产物（参数可覆盖 clang 与存储路径）
./target/release/kerneltracker build --llvm-compiler clang --wllvm-bc-store /tmp/bc -- make -j"$(nproc)"

# 从二进制提取 Bitcode
./target/release/kerneltracker extract-bc -i <输入> [-o <输出>]

# 对 Bitcode 插桩（可选污点、隐式流、规则文件、abilist 等）
./target/release/kerneltracker instrument-bc -i <输入.bc> [-o <输出.bc>] \
  [--enable-taint] [--enable-implicit-data-flow] \
  [--force-exec-rules-file <rules.json>] [--abilist <路径1,路径2>]

# 对编译目标插桩（bin / obj）
./target/release/kerneltracker instrument-target -i <输入> [-o <输出>] \
  [--build-target bin|obj] [--enable-taint] ...
```

调试日志：

```bash
./target/release/kerneltracker --debug <子命令> ...
```

## 构建 LLVM Pass 与运行时（`llvm/`）

`llvm/` 用 Meson 一次构建：**多个 LLVM Pass 动态库**、**ring_buf / vishmem 相关组件**，以及在内核树规则下编译的 **`kt_runtime.o`**（供插桩后模块链接）。

### 1. 前置条件

- 已安装与目标 Clang **同主版本** 的 LLVM，且 `llvm-config` 在 `PATH` 中。
- 已安装 **fmt**、**nlohmann_json**（开发包，供 Meson 解析依赖）。
- 准备好 **与你要编译的驱动模块一致** 的 **Linux 内核源码根目录**（未必要完整编译完内核，但路径需真实存在且含对应 arch 头文件）。

### 2. 配置与编译

**必须**通过 `-Dlinux_dir` 指定内核源码根目录（否则 Meson 会直接报错退出）：

```bash
cd llvm

# 建议将安装前缀指到「本仓库根目录」下的 install/，便于与下文 RFUZZER 布局或本地路径统一
meson setup build \
  -Dlinux_dir=/绝对路径/到你的/linux-6.x \
  --prefix="$(pwd)/../install"

meson compile -C build
meson install -C build
```

### 3. 主要安装产物（默认 `--prefix=../install` 时）

| 路径（相对仓库根） | 作用 |
|-------------------|------|
| `install/lib/libForceExecutionPass.so` | 强制执行 / 规则类 Pass（`opt -load`） |
| `install/lib/libTaintFlowSanitizerPass.so` | 污点相关 Pass |
| `install/lib/libPrintIoInstructionPass.so` | IO 指令打印类 Pass |
| `install/lib/taint/kt_runtime.o` | 运行时与内核侧 ABI，**插桩后重链模块时常用** |
| `install/lib/taint/*.a` / `*.so` | 用户态 transport 等（按目标是否构建而定） |

> 该项目是论文RFuzzer中的一部分，现在只提供编译后的版本，LLVM的Pass源码将在论文发表后开源，敬请期待。

仅调试 Pass 本体而不安装时，也可在 `llvm/build` 下找到对应的 `.so`，但 **`instrument-*` 子命令默认从仓库下的 `install/lib/` 加载**，见下一节。

### 4. 架构说明

根目录 `llvm/meson.build` 里为解析内核头文件，**写死了 `arch/x86` 等路径**，当前工程按 **x86_64 内核头文件布局** 配置。若目标为其他架构，需要自行改 Meson 中的 `include_directories` 与宏定义。

---

## 构建内核与内核模块（产出 Bitcode）

### 1. 典型目标

- **树外模块（out-of-tree）**：在模块目录中通过 `make -C $KERNEL_DIR M=$PWD modules` 编译（示例见 [`examples/edu_driver/Makefile`](examples/edu_driver/Makefile) 中的 `KERNEL_DIR`、`modules` 目标）。
- 若需要 **后续 `extract-bc` / `instrument-target`**，编译阶段应走 **wllvm**，使产物中带有可抽取的 Bitcode。

### 2. 使用 `kerneltracker build`（推荐）

[`src/subcmd/build.rs`](src/subcmd/build.rs) 会在你传入的 `make …` 前自动注入内核侧常用选项与环境变量，例如：

- `LLVM=1`、`CC=wllvm`、`CXX=wllvm++`
- `CFLAGS_KERNEL=-mcmodel=kernel`
- `LLVM_COMPILER`（由 `--llvm-compiler` 指定，默认 `clang`）
- `WLLVM_BC_STORE`、`WLLVM_ARTIFACT_STORE`（由 CLI 参数指定）

示例（在**模块源码目录**执行，且该目录 Makefile 使用 `M=$(PWD)` 这类写法）：

```bash
kerneltracker build \
  --llvm-compiler clang \
  --wllvm-bc-store /tmp/wllvm-bc \
  --wllvm-artifact-store /tmp/wllvm-art \
  -- make -C /绝对路径/到你的/linux-6.x M="$(pwd)" modules
```

也可把 `make` 的第一个参数写成 `make`，后续接 `-C`、`M=` 等（与当前 CLI 的 `trailing_var_arg` 一致）。

### 3. 手动设置环境（等价思路）

若不通过 `kerneltracker build`，需自行保证与上面一致：`CC`/`CXX` 为 wllvm、`LLVM=1`、以及正确的 `WLLVM_BC_STORE` / `LLVM_COMPILER` 等，否则 `extract-bc` 往往无法得到有效 `.bc`。

### 4. 与 `extract-bc` / `instrument-*` 的路径约定

当前实现中：

- **`extract-bc` / `instrument-*`** 依赖环境变量 **`RFUZZER_DIR`**，并假定本仓库位于  
  `$RFUZZER_DIR/analyser/taint_analyser/kerneltracker/`（见 [`src/subcmd/utils.rs`](src/subcmd/utils.rs)）。  
  若你**只克隆了本仓库**，可通过目录软链接等方式让该路径指向你的 `KernelTracker` 根目录，再设置 `RFUZZER_DIR`。
- Pass 与 `kt_runtime.o` 的默认查找路径为 **`$上述 kerneltracker 根目录/install/lib/...`**，因此 **`meson install` 的 `--prefix` 应对准该仓库根下的 `install/`**（见上一节）。

示例脚本里也会检查 `RFUZZER_DIR`，例如 [`examples/edu_driver/run_kerneltracker.sh`](examples/edu_driver/run_kerneltracker.sh)。

### 5. 示例驱动与常见问题

- **示例**：[`examples/edu_driver/`](examples/edu_driver/)（先根据其中 `Makefile` 修改 `KERNEL_DIR`）。
- **插桩后 `insmod` 与 `__patchable_function_entries`**：见 [`examples/edu_driver/STARTUP.md`](examples/edu_driver/STARTUP.md)、[`examples/edu_driver/README_FIX.zh.md`](examples/edu_driver/README_FIX.zh.md)。CLI 在 `instrument-target` 流程里也会用 `objcopy -R __patchable_function_entries` 做后置处理（见 `src/subcmd/instrument.rs`）。

---

## 手动用 `opt` 加载 Pass（可选）

与 [`llvm/README.md`](llvm/README.md) 类似，在已知 Pass 名称的前提下可手动调试：

```bash
opt -load ./install/lib/libForceExecutionPass.so -force-execution-pass input.bc -o out.bc
```

具体 Pass 参数以源码与 `opt --help` 为准；日常流水线更推荐 **`kerneltracker instrument-bc` / `instrument-target`**。

---

若需要补充「端到端 QEMU + ivshmem 启动」或与固定内核 / LLVM 版本组合的 **Quickstart**，可直接在 issue 或 PR 中附上实际命令与路径。
