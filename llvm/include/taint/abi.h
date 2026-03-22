/*
 * @Author: killuayz 2959243019@qq.com
 * @Date: 2025-09-21 06:49:51
 * @LastEditors: killuayz 2959243019@qq.com
 * @LastEditTime: 2025-10-04 05:32:30
 * @FilePath: /kerneltracker/llvm/include/taint/abi.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef TAINT_ABI_H
#define TAINT_ABI_H
#include <linux/types.h>
#include "taint/taint_label.h"
#include <linux/atomic.h>

// extern TaintTable *__kerneltracker_taint_table;

// extern AddrLabelMap *__kerneltracker_addr_label_map;

// extern int kernertracker_inited;

// 检查污点模块是否初始化
int __kerneltracker_is_initialized(void);
// 初始化污点模块
notrace void __kerneltracker_initialize(void);
// 为某一个内存地址绑定内存标签
void __kerneltracker_set_label(const void *addr, taint_label_t label, u64 size);
// 清除某一个内存地址与污点标签的绑定关系
void __kerneltracker_unbind_label(const void *addr);
// 获取内存地址对应的污点标签
taint_label_t __kerneltracker_get_label(const void *addr);
// 将两个污点标签进行融合
taint_label_t __kerneltracker_union_labels(taint_label_t l1, taint_label_t l2);
// 创建一个新的污点标签
taint_label_t __kerneltracker_create_label(void);
// 创建一个新的 IO 污点标签
taint_label_t __kerneltracker_create_label_io(void);
// 可变参数函数的包装函数
void __kerneltracker_vararg_wrapper(char *fname);
// 未实现，报出错误
void __kerneltracker_unimplemented(char *fname);
void __kerneltracker_wrapper_extern_weak_null(const void *addr, char *fname);
taint_label_t __kerneltracker_union_load(const void *addr, u64 size);
void __kerneltracker_memcopy_label(const void *src, const void *dst, u64 size);
void __kerneltracker_log_integer_cmp(u64 left_operand, u64 right_operand, u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid, char *module_name, char *func_name, u32 row, u32 col);
void __kerneltracker_log_float_cmp(double left_operand, double right_operand, u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid, char *module_name, char *func_name, u32 row, u32 col);
void __kerneltracker_log_integer_cmp_fast(u64 left_operand, u64 right_operand, u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid);
void __kerneltracker_log_float_cmp_fast(double left_operand, double right_operand, u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid);


#endif 