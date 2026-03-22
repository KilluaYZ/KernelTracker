# 使用内核构建系统编译 abi.c 和 taint_label.c 为 .o 文件
# 这些 .o 文件可以在链接内核模块时使用

# 获取 Linux 内核源码目录
linux_dir = get_option('linux_dir')

# 使用 custom_target 调用内核 Makefile 编译 .o 文件
# 注意：内核构建系统会将 .o 文件输出到源码目录，而不是构建目录
ring_buf_build = custom_target('ring_buf_build',
  output: 'ring_buf.o',
  input: ['ring_buf.c', 'Makefile'],
  command: [
    'sh', '-c',
    'cd ' + meson.current_source_dir() + ' && make clean && make objects KERNEL_DIR=' + linux_dir + ' LLVM=1 '
  ],
  build_by_default: true,
  install: false
)

# 使用 clang 编译 ring_buf.c 为用户态的动态链接库 (.so)
ring_buf_shared = shared_library('ring_buf',
  'ring_buf.c',
  include_directories: include_directories('../../include'),
  c_args: [
    '-Wall',
    '-Wextra',
    '-O0',
    '-fPIC',
    '-std=c11',
    '-pthread',
    '-Wno-gnu-zero-variadic-macro-arguments',
    '-Wno-c11-extensions'
  ],
  link_args: [ '-lpthread' ],
  install: true,
  install_dir: get_option('libdir') / 'ring_buf',
  build_by_default: true
)

# 使用 clang 编译 ring_buf.c 为用户态的静态链接库 (.a)
ring_buf_static = static_library('ring_buf',
  'ring_buf.c',
  include_directories: include_directories('../../include'),
  c_args: [
    '-Wall',
    '-Wextra',
    '-O0',
    '-fPIC',
    '-std=c11',
    '-pthread',
    '-Wno-gnu-zero-variadic-macro-arguments',
    '-Wno-c11-extensions'
  ],
  link_args: [ '-lpthread' ],
  install: true,
  install_dir: get_option('libdir') / 'ring_buf',
  build_by_default: true
)

# 导出 ring_buf_user 静态库供其他模块使用
ring_buf_user_static_dep = declare_dependency(
  link_with: ring_buf_static,
  include_directories: include_directories('../../include')
)

# 可选：安装头文件供外部使用
install_headers(
  '../../include/ring_buf/ring_buf.h',
  subdir: 'ring_buf'
)

# 导出构建目标供其他模块使用
set_variable('ring_buf_static', ring_buf_static)
set_variable('ring_buf_shared', ring_buf_shared)