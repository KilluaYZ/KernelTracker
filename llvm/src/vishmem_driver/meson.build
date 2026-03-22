# 使用内核构建系统编译 uio_pci_kerneltracker.c 为内核模块
# 获取 Linux 内核源码目录
linux_dir = get_option('linux_dir')

# 获取 ring_buf 构建目标
ring_buf_build = get_variable('ring_buf_build', '')

# 使用 custom_target 调用内核 Makefile 编译内核模块
# 注意：内核构建系统会将 .ko 文件输出到源码目录，而不是构建目录
uio_pci_kerneltracker_driver_build = custom_target(
  'uio_pci_kerneltracker_build',
  output: ['uio_pci_kerneltracker_driver.ko', 'test_cross_os_communication_driver.ko'],
  input: ['uio_pci_kerneltracker.c', 'test_cross_os_communication.c', 'Makefile'],
  depends: [ring_buf_build],
  command: [
    'sh',
    '-c', 'cd '
    + meson.current_source_dir()
    + ' && make clean && make -C '
    + linux_dir
    + ' M='
    + meson.current_source_dir()
    + ' LLVM=1 modules && cp '
    + meson.current_source_dir()
    + '/uio_pci_kerneltracker_driver.ko '
    + meson.current_build_dir()
    + '/uio_pci_kerneltracker_driver.ko && cp '
    + meson.current_source_dir()
    + '/test_cross_os_communication_driver.ko '
    + meson.current_build_dir()
    + '/test_cross_os_communication_driver.ko',
  ],
  build_by_default: true,
  install: true,
  install_dir: get_option('libdir') / 'drivers',
)

# 导出 ring_buf_user 动态库供其他模块使用
uio_pci_kerneltracker_driver_dep = declare_dependency(
  link_with: uio_pci_kerneltracker_driver_build,
  include_directories: include_directories('../../include'),
)

# 获取 ring_buf_user 依赖
ring_buf_user_static_dep = get_variable('ring_buf_user_static_dep', '')

# 编译 HostOS 用户态程序 test_hostos_reader
# 使用 clang 编译器
test_hostos_reader = executable(
  'test_hostos_reader',
  'test_hostos_reader.c',
  include_directories: [
    include_directories('../../include'),
  ],
  dependencies: [
    ring_buf_user_static_dep # 链接 ring_buf_user 静态库,,
  ],
  c_args: [
    '-Wall',
    '-Wextra',
    '-O2',
    '-std=c99',
    '-D_GNU_SOURCE', # 启用 GNU 扩展
    '-fsanitize=address', # 启用 ASan
    '-fno-omit-frame-pointer', # 便于栈回溯
    '-g' # 生成调试符号,,
  ],
  link_args: [
    '-lpthread',
    '-fsanitize=address' # 链接 ASan 运行时,,
  ],
  build_by_default: true,
  install: true,
  install_dir: get_option('bindir'),
)

# 导出构建目标供其他模块使用
set_variable('uio_pci_kerneltracker_driver_build', uio_pci_kerneltracker_driver_build)