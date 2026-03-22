# 使用内核构建系统编译 abi.c 和 taint_label.c 为 .o 文件
# 这些 .o 文件可以在链接内核模块时使用

# 获取 Linux 内核源码目录
linux_dir = get_option('linux_dir')

# 获取 ring_buf 构建目标
ring_buf_static = get_variable('ring_buf_static', '')
ring_buf_shared = get_variable('ring_buf_shared', '')

# 获取 uio_pci_kerneltracker_driver 构建目标
uio_pci_kerneltracker_driver_build = get_variable('uio_pci_kerneltracker_driver_build', '')

# 使用 custom_target 调用内核 Makefile 编译 .o 文件
# 注意：内核构建系统会将 .o 文件输出到源码目录，而不是构建目录
kt_runtime_build = custom_target(
  'kt_runtime_build',
  output: 'kt_runtime.o',
  input: ['abi.c', 'taint_label.c', 'transport.c', 'Makefile'],
  depends: [ring_buf_static, uio_pci_kerneltracker_driver_build],
  command: [
    'sh',
    '-c', 'cd '
    + meson.current_source_dir()
    + ' && make clean && make objects KERNEL_DIR='
    + linux_dir
    + ' LLVM=1 && cp '
    + meson.current_source_dir()
    + '/kt_runtime.o '
    + meson.current_build_dir()
    + '/kt_runtime.o',
  ],
  build_by_default: true,
  install: true,
  install_dir: get_option('libdir') / 'taint',
)

# 使用clang编译transport.c 为用户态程序编译静态链接库（.a）
taint_transport_static = static_library(
  'transport',
  'transport.c',
  include_directories: include_directories('../../include'),
  c_args: [
    '-Wall',
    '-Wextra',
    '-fPIC',
    '-std=c11',
    '-pthread',
    '-Wno-gnu-zero-variadic-macro-arguments',
    '-Wno-c11-extensions',
  ],
  link_args: ['-lpthread'],
  install: true,
  install_dir: get_option('libdir') / 'taint',
  build_by_default: true,
)

# 使用clang编译transport.c 为用户态程序编译动态链接库（.so）
taint_transport_shared = shared_library(
  'transport',
  'transport.c',
  include_directories: include_directories('../../include'),
  c_args: [
    '-Wall',
    '-Wextra',
    '-fPIC',
    '-std=c11',
    '-pthread',
    '-Wno-gnu-zero-variadic-macro-arguments',
    '-Wno-c11-extensions',
  ],
  link_args: ['-lpthread'],
  link_with: [ring_buf_shared],
  install: true,
  install_dir: get_option('libdir') / 'taint',
  build_by_default: true,
)

set_variable('taint_transport_static', taint_transport_static)
set_variable('taint_transport_shared', taint_transport_shared)

# 导出 taint_transport 静态库供其他模块使用
taint_transport_static_dep = declare_dependency(
  link_with: taint_transport_static,
  include_directories: include_directories('../../include'),
)

# 导出依赖项供其他模块使用
set_variable('taint_transport_static_dep', taint_transport_static_dep)

ring_buf_user_static_dep = get_variable('ring_buf_user_static_dep', '')

# 编译 HostOS 用户态程序 test_hostos_taint_info_reader
# 使用 clang 编译器
test_hostos_taint_info_reader = executable(
  'test_hostos_taint_info_reader',
  'test_hostos_taint_info_reader.c',
  include_directories: [
    include_directories('../../include'),
  ],
  dependencies: [taint_transport_static_dep, ring_buf_user_static_dep],
  c_args: [
    '-Wall',
    '-Wextra',
    '-O2',
    '-std=c99',
    '-D_GNU_SOURCE', # 启用 GNU 扩展
    '-fsanitize=address', # 启用 ASan
    '-fno-omit-frame-pointer', # 便于栈回溯
    '-g' # 生成调试符号,,,
  ],
  link_args: [
    '-lpthread',
    '-fsanitize=address' # 链接 ASan 运行时,,,
  ],
  build_by_default: true,
  install: true,
  install_dir: get_option('bindir'),
)

# 可选：安装头文件供外部使用
install_headers(
  '../../include/taint/abi.h',
  '../../include/taint/taint_label.h',
  '../../include/taint/taint_utils.h',
  '../../include/taint/transport.h',
  subdir: 'taint',
)
