project('KernelTrackerPass', ['c', 'cpp'],
  version: '0.1.0',
  default_options: [
    'cpp_std=c++17',
    'warning_level=3',
    'buildtype=debug'
  ]
)

# 查找LLVM依赖
# 使用 llvm-config 来获取静态链接信息
llvm_config = find_program('llvm-config', required: true)

# 获取 LLVM 的编译标志和链接标志
llvm_cppflags = run_command(llvm_config, '--cppflags', check: true).stdout().strip()
llvm_ldflags = run_command(llvm_config, '--ldflags', '--libs', '--system-libs', check: true).stdout().strip()

# 创建自定义依赖
llvm_dep = declare_dependency(
  compile_args: llvm_cppflags.split(),
  link_args: llvm_ldflags.split()
)

# 查找其他依赖
fmt_dep = dependency('fmt', required: true)
nlohmann_json_dep = dependency('nlohmann_json', required: true)

# 配置Linux内核源码依赖
linux_dir = get_option('linux_dir')
if linux_dir == ''
  error('必须通过 -Dlinux_dir=<path> 选项指定Linux内核源码根目录')
endif

# 创建Linux内核头文件依赖
# Linux内核头文件通常在以下目录中：
# - include/
# - include/uapi/
# - arch/x86/include/ (或其他架构)
# - arch/x86/include/generated/
linux_dep = declare_dependency(
  include_directories: [
    include_directories(linux_dir / 'include'),
    include_directories(linux_dir / 'include/uapi'),
    include_directories(linux_dir / 'arch/x86/include'),
    include_directories(linux_dir / 'arch/x86/include/generated'),
    include_directories(linux_dir / 'arch/x86/include/uapi'),
    include_directories(linux_dir / 'arch/x86/include/generated/uapi'),
  ],
  compile_args: [
    '-D__KERNEL__',
    '-DCONFIG_X86_64',
    '-DCONFIG_64BIT',
    '-DCONFIG_PAGE_SHIFT=12',
    '-DCONFIG_PHYSICAL_START=0x1000000',
    '-DCONFIG_PHYSICAL_ALIGN=0x200000',
    '-D__ASSEMBLY__=0',
  ]
)

# 添加包含目录
include_dirs = include_directories('include')

subdir('src')