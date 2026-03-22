# ForceExecutionPass LLVM插件

这是一个LLVM Pass插件，用于选择性执行或跳过程序中的某些代码块。

## 构建说明

### 使用Meson构建

```bash
# 创建构建目录
mkdir build
cd build

# 配置项目
meson setup ..

# 构建项目
meson compile

# 安装到系统
meson install
```

### 构建选项

- `llvm_version`: 指定LLVM版本要求（默认：10.0）
- `build_examples`: 是否构建示例程序（默认：false）
- `enable_tests`: 是否启用测试（默认：false）

## 依赖项

- LLVM (>= 10.0)
- spdlog
- nlohmann_json

## 使用方法

构建完成后，会生成 `libForceExecutionPass.so` 共享库文件。

可以通过LLVM的opt工具使用该Pass：

```bash
opt -load ./libForceExecutionPass.so -force-execution-pass your_module.bc -o output.bc
```

## 环境变量

设置 `FORCE_EXECUTION_RULE_FILE_PATH` 环境变量来指定规则文件路径：

```bash
export FORCE_EXECUTION_RULE_FILE_PATH=/path/to/rules.json
```

## 规则文件格式

规则文件使用JSON格式：

```json
[
  {
    "enabled": true,
    "name": "skip_function_example",
    "type": "SKIP_FUNC",
    "function_name": "function_to_skip",
    "return_value": 0
  }
]
```

## 支持的操作类型

- `SKIP_FUNC`: 跳过函数执行
- `SKIP_LOOP`: 跳过循环执行  
- `SKIP_COND`: 跳过条件分支执行
- `EXECUTE_LOOP`: 强制执行循环
- `EXECUTE_COND`: 强制执行条件分支
