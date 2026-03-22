# Pass-specific meson.build for KernelTracker

fs = import('fs')

pass_sources_present = (
  fs.exists('ForceExecutionPass.cpp')
  and fs.exists('TaintFlowSanitizerPass.cpp')
  and fs.exists('PrintIoInstructionPass.cpp')
)

if pass_sources_present
  # 编译 Pass
  force_execution_pass = shared_library(
    'ForceExecutionPass',
    ['ForceExecutionPass.cpp'],
    include_directories: include_directories('../../include'),
    # LLVM 是用 -fno-rtti 编译的，所以插件也需要禁用 RTTI
    cpp_args: ['-w', '-fno-rtti'],
    dependencies: [
      llvm_dep,
      fmt_dep,
      nlohmann_json_dep
    ],
  )

  # data_flow_sanitizer = shared_library(
  #   'DataFlowSanitizer',
  #   ['DataFlowSanitizer.cpp'],
  #   include_directories: include_directories('../../include'),
  #   cpp_args: ['-w', '-fno-rtti'],
  #   dependencies: [
  #     llvm_dep
  #   ],
  #   install: true,
  #   install_dir: get_option('libdir')
  # )

  data_flow_sanitizer = shared_library(
    'TaintFlowSanitizerPass',
    ['TaintFlowSanitizerPass.cpp'],
    include_directories: include_directories('../../include'),
    cpp_args: ['-w', '-fno-rtti'],
    dependencies: [
      llvm_dep,
      fmt_dep
    ],
  )

  print_io_instruction = shared_library(
    'PrintIoInstructionPass',
    ['PrintIoInstructionPass.cpp'],
    include_directories: include_directories('../../include'),
    cpp_args: ['-w', '-fno-rtti'],
    dependencies: [
      llvm_dep,
      fmt_dep
    ],
  )

  # meson install：安装构建产物
  install_data(
    force_execution_pass,
    data_flow_sanitizer,
    print_io_instruction,
    install_dir: get_option('libdir'),
  )
else
  # 目录内无 .cpp 时（例如仅携带预构建 .so）：直接安装现有插件
  install_data(
    files(
      'libForceExecutionPass.so',
      'libTaintFlowSanitizerPass.so',
      'libPrintIoInstructionPass.so',
    ),
    install_dir: get_option('libdir'),
  )
endif
