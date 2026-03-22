/*
 * @Author: killuayz 2959243019@qq.com
 * @Date: 2025-09-21 06:49:51
 * @LastEditors: killuayz 2959243019@qq.com
 * @LastEditTime: 2025-10-04 05:33:34
 * @FilePath: /kerneltracker/llvm/src/taint/abi.c
 * @Description: 对之前的TaintLabel相关api进行包装，提供用户更容易使用的api
 *
 * Copyright (c) 2025 by ${git_name_email}, All Rights Reserved.
 */
#include "taint/abi.h"
#include "taint/taint_label.h"
#include "taint/taint_utils.h"
#include "taint/transport.h"
#include <asm-generic/errno-base.h>
#include <linux/bug.h>
#include <linux/module.h>

static TaintTable *__kerneltracker_taint_table = NULL;
static AddrLabelMap *__kerneltracker_addr_label_map = NULL;
static uint64_t rfvd_pd = 0;  // 设备模型id

int __kerneltracker_is_initialized(void) {
  return (__kerneltracker_taint_table != NULL && __kerneltracker_addr_label_map != NULL) ? 1 : 0;
}

// 确保初始化的辅助函数（不使用 notrace，因为可能被其他函数调用）
static void ensure_initialized(void) {
  if (!__kerneltracker_taint_table || !__kerneltracker_addr_label_map) {
    __kerneltracker_initialize();
  }
}

// 使用 notrace 属性避免 ftrace 和 return thunk 检查
notrace void __kerneltracker_initialize(void) {
  TAINT_INFO("kerneltracker_initialize start.\n");
  // 初始化污点标签表
  int ret = 0;
  if (!__kerneltracker_taint_table) {
    ret = taint_table_init(&__kerneltracker_taint_table);
    if (ret < 0) {
      TAINT_ERR("kerneltracker_initialize: taint_table_init failed with code : %d\n", ret);
      return;
    }
  }
  // 初始化地址-污点表
  if (!__kerneltracker_addr_label_map) {
    ret = addr_label_map_interval_init(&__kerneltracker_addr_label_map);
    if (ret < 0) {
      TAINT_ERR("kerneltracker_initialize: addr_label_map_interval_init failed with "
                "code : %d\n",
                ret);
      return;
    }
  }
  // 初始化IO信息环形缓冲区
  TAINT_INFO("start to init io info ring buf\n");
  ret = taint_transport_init_io_info_ring_buf();
  if (ret < 0) {
    if(ret == -EEXIST) {
      TAINT_INFO("kerneltracker_initialize: taint_transport_init_io_info_ring_buf is initialized, skip.");
    } else {
      TAINT_ERR("kerneltracker_initialize: taint_transport_init_io_info_ring_buf failed with code : %d\n", ret);
      return;
    }
  }

  // 初始化污点信息环形缓冲区
  TAINT_INFO("start to init taint info ring buf\n");
  ret = taint_transport_init_taint_info_ring_buf();
  if (ret < 0) {
    if(ret == -EEXIST) {
      TAINT_INFO("kerneltracker_initialize: taint_transport_init_taint_info_ring_buf is initialized, skip.");
    } else {
      TAINT_ERR("kerneltracker_initialize: taint_transport_init_taint_info_ring_buf failed with code : %d\n", ret);
      return;
    }
  }

  // 设置标志flag
  // kernertracker_inited = 1;
  TAINT_INFO("kerneltracker_initialize success, rfvd_pd = %llu.\n", rfvd_pd);
}

void __kerneltracker_set_label(const void *addr, taint_label_t label, u64 size) {
  __set_taint_label(__kerneltracker_addr_label_map, addr, label, size);
}

void __kerneltracker_unbind_label(const void *addr) {
  TAINT_INFO("__kerneltracker_unbind_label: addr = %#x\n", addr);
  __unbind_taint_label(__kerneltracker_addr_label_map, addr);
}

taint_label_t __kerneltracker_get_label(const void *addr) {
  TAINT_INFO("__kerneltracker_get_label: addr = %#x\n", addr);
  return __get_taint_label(__kerneltracker_addr_label_map, addr);
}

taint_label_t __kerneltracker_union_labels(taint_label_t l1, taint_label_t l2) {
  TAINT_INFO("__kerneltracker_union_labels: l1 = %llu, l2 = %llu\n", l1, l2);
  ensure_initialized();
  if (!__kerneltracker_taint_table) {
    TAINT_ERR("__kerneltracker_union_labels: initialization failed, taint_table is null\n");
    return 0;
  }
  return __union_taint_labels(__kerneltracker_taint_table, l1, l2);
}

taint_label_t __kerneltracker_create_label(void) {
  TAINT_INFO("__kerneltracker_create_label: create a new label\n");
  ensure_initialized();
  if (!__kerneltracker_taint_table) {
    TAINT_ERR("__kerneltracker_create_label: initialization failed, taint_table is null\n");
    return 0;
  }
  return __create_taint_label(__kerneltracker_taint_table);
}

taint_label_t __kerneltracker_create_label_io(void) {
  ensure_initialized();
  if (!__kerneltracker_taint_table) {
    TAINT_ERR("__kerneltracker_create_label_io: initialization failed, taint_table is null\n");
    return 0;
  }
  taint_label_t label = __create_taint_label_io(__kerneltracker_taint_table);
  TAINT_INFO("__kerneltracker_create_label: create a new io label: %llu\n", label);
  return label;
}

void __kerneltracker_vararg_wrapper(char *fname) {
  TAINT_ERR("FATAL: KernelTracker: unsupported indirect call to vararg functions.\n");
  BUG();
}

void __kerneltracker_unimplemented(char *fname) {
  TAINT_ERR("__kerneltracker_unimplemented: call to uninstrumented function %s.\n", fname);
}

void __kerneltracker_wrapper_extern_weak_null(const void *addr, char *fname) {
  if (!addr) {
    TAINT_ERR("__kerneltracker_wrapper_extern_weak_null: kerneltracker "
              "generated wrapper calling null "
              "extern_weak function %s\n If this only happens with "
              "kerneltracker, the "
              "kerneltracker instrumentation pass may be accidentally "
              "optimizing out a "
              "null check\n",
              fname);
  }
}

taint_label_t __kerneltracker_union_load(const void *addr, u64 size) {
  TAINT_INFO("__kerneltracker_union_load: addr = %#x, size = %lld\n", addr, size);
  ensure_initialized();
  if (!__kerneltracker_taint_table || !__kerneltracker_addr_label_map) {
    TAINT_ERR("__kerneltracker_union_load: initialization failed, taint_table or addr_label_map is null\n");
    return 0;
  }
  return __get_union_taint_label(__kerneltracker_taint_table, __kerneltracker_addr_label_map, addr, size);
}

void __kerneltracker_memcopy_label(const void *src, const void *dst, u64 size) {
  TAINT_INFO("__kerneltracker_memcopy_label: src = %#x, dst = %#x, size = %lld\n", src, dst, size);
  return __memcopy_label(__kerneltracker_addr_label_map, src, dst, size);
}

void __kerneltracker_log_integer_cmp(u64 left_operand, u64 right_operand, u64 left_shadow, u64 right_shadow,
                                     u32 predicate, u32 cmpid, char *module_name, char *func_name, u32 row, u32 col) {

  ensure_initialized();
  if (!__kerneltracker_taint_table) {
    TAINT_ERR("__kerneltracker_log_integer_cmp: initialization failed, taint_table is null\n");
    return;
  }

  TAINT_INFO("kerneltracker_log_integer_cmp: %s:%s:%d:%d: cmpid = %d: left_operand = %#llx, right_operand = %#llx, "
             "left_shadow = %#llx, right_shadow = %#llx, predicate = %#x\n",
             module_name, func_name, row, col, cmpid, left_operand, right_operand, left_shadow, right_shadow, predicate);

  TAINT_INFO("kerneltracker_log_integer_cmp: left_shadow = ");
  taint_table_print_by_label(__kerneltracker_taint_table, left_shadow);
  TAINT_INFO("kerneltracker_log_integer_cmp: right_shadow = ");
  taint_table_print_by_label(__kerneltracker_taint_table, right_shadow);
  // 将这个label log到共享内存中
  int ret = 0;
  if ((ret = taint_transport_set_taint_info_integer_cmp(__kerneltracker_taint_table, left_operand, right_operand,
                                                        left_shadow, right_shadow, predicate, cmpid, module_name,
                                                        func_name, row, col, rfvd_pd)) < 0) {
    TAINT_ERR("kerneltracker_log_integer_cmp: fail to set taint info -> %d\n", ret);
    return;
  }
}

void __kerneltracker_log_float_cmp(double left_operand, double right_operand, u64 left_shadow, u64 right_shadow,
                                   u32 predicate, u32 cmpid, char *module_name, char *func_name, u32 row, u32 col) {
  TAINT_INFO("kerneltracker_log_float_cmp: %s:%s:%d:%d: cmpid = %d: left_operand = %lf, right_operand = %lf, "
             "left_shadow = %#llx, right_shadow = %#llx, predicate = %#x\n",
             module_name, func_name, row, col, cmpid, left_operand, right_operand, left_shadow, right_shadow, predicate);
}

void __kerneltracker_log_integer_cmp_fast(u64 left_operand, u64 right_operand, u64 left_shadow, u64 right_shadow,
                                          u32 predicate, u32 cmpid) {
  ensure_initialized();
  if (!__kerneltracker_taint_table) {
    TAINT_ERR("__kerneltracker_log_integer_cmp_fast: initialization failed, taint_table is null\n");
    return;
  }

  TAINT_INFO("kerneltracker_log_integer_cmp_fast: cmpid = %d: left_operand = %#llx, right_operand = %#llx, "
             "left_shadow = %#llx, right_shadow = %#llx, predicate = %#x\n",
             cmpid, left_operand, right_operand, left_shadow, right_shadow, predicate);
  TAINT_INFO("__kerneltracker_log_integer_cmp_fast: left_shadow = ");
  taint_table_print_by_label(__kerneltracker_taint_table, left_shadow);
  TAINT_INFO("__kerneltracker_log_integer_cmp_fast: right_shadow = ");
  taint_table_print_by_label(__kerneltracker_taint_table, right_shadow);
  // 将这个label log到共享内存中
  int ret = 0;
  if ((ret = taint_transport_set_taint_info_integer_cmp_fast(__kerneltracker_taint_table, left_operand, right_operand,
                                                             left_shadow, right_shadow, predicate, cmpid, rfvd_pd)) < 0) {
    TAINT_ERR("__kerneltracker_log_integer_cmp_fast: fail to set taint info -> %d\n", ret);
    return;
  }
}

void __kerneltracker_log_float_cmp_fast(double left_operand, double right_operand, u64 left_shadow, u64 right_shadow,
                                        u32 predicate, u32 cmpid) {
  TAINT_INFO("kerneltracker_log_float_cmp_fast: cmpid = %d: left_operand = %lf, right_operand = %lf, "
             "left_shadow = %#llx, right_shadow = %#llx, predicate = %#x\n",
             cmpid, left_operand, right_operand, left_shadow, right_shadow, predicate);
}

// 模块信息（当作为内核模块编译时需要）
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("KernelTracker Taint Analysis Runtime");
MODULE_AUTHOR("KernelTracker Team");

// 定义模块参数 rfvd_pd
// 参数名: rfvd_pd
// 类型: ullong (uint64_t, unsigned long long)
// 权限: S_IRUGO | S_IWUSR (所有用户可读，root可写)
// 描述: 设备模型id (Device model id)
module_param(rfvd_pd, ullong, S_IRUGO | S_IWUSR);
MODULE_PARM_DESC(rfvd_pd, "Device model id (pd) for this module execution");