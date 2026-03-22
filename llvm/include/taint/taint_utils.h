/*
 * @Author: killuayz 2959243019@qq.com
 * @Date: 2025-09-21 06:49:51
 * @LastEditors: killuayz 2959243019@qq.com
 * @LastEditTime: 2025-10-04 05:39:59
 * @FilePath: /llvm/include/taint/taint_utils.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置
 * 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef TAINT_UTILS_H
#define TAINT_UTILS_H
#include "config.h"
#include <linux/printk.h>
#include <linux/types.h>
#include <linux/limits.h>
#include <uapi/asm-generic/errno-base.h>

#if RFVD_TAINT_DEBUG == 1
#define TAINT_INFO(fmt, ...) printk(KERN_INFO "[TAINT] " fmt, ##__VA_ARGS__)
#define TAINT_ERR(fmt, ...) printk(KERN_INFO "[TAINT] ERROR " fmt, ##__VA_ARGS__)
#else
#define TAINT_INFO(fmt, ...) do {} while(0)
#define TAINT_ERR(fmt, ...) do {} while(0)
#endif

static inline int safe_add_u64(u64 a, u64 b, u64 *sum) {
  if (!sum) {
    TAINT_ERR("safe_add_u64: sum is null.\n");
    return -EINVAL;
  }
  // 检查是否会发生溢出
  if (a > U64_MAX - b) {
    TAINT_ERR("safe_add_u64: a = %lld, b = %lld, a + b overflow.\n", a, b);
    return -EINVAL;
  }
  *sum = a + b;
  return 0;
}

/// This enumeration lists the possible predicates for CmpInst subclasses.
/// Values in the range 0-31 are reserved for FCmpInst, while values in the
/// range 32-64 are reserved for ICmpInst. This is necessary to ensure the
/// predicate values are not overlapping between the classes.
///
/// Some passes (e.g. InstCombine) depend on the bit-wise characteristics of
/// FCMP_* values. Changing the bit patterns requires a potential change to
/// those passes.
enum Predicate : unsigned {
  // Opcode            U L G E    Intuitive operation
  FCMP_FALSE = 0, ///< 0 0 0 0    Always false (always folded)
  FCMP_OEQ = 1,   ///< 0 0 0 1    True if ordered and equal
  FCMP_OGT = 2,   ///< 0 0 1 0    True if ordered and greater than
  FCMP_OGE = 3,   ///< 0 0 1 1    True if ordered and greater than or equal
  FCMP_OLT = 4,   ///< 0 1 0 0    True if ordered and less than
  FCMP_OLE = 5,   ///< 0 1 0 1    True if ordered and less than or equal
  FCMP_ONE = 6,   ///< 0 1 1 0    True if ordered and operands are unequal
  FCMP_ORD = 7,   ///< 0 1 1 1    True if ordered (no nans)
  FCMP_UNO = 8,   ///< 1 0 0 0    True if unordered: isnan(X) | isnan(Y)
  FCMP_UEQ = 9,   ///< 1 0 0 1    True if unordered or equal
  FCMP_UGT = 10,  ///< 1 0 1 0    True if unordered or greater than
  FCMP_UGE = 11,  ///< 1 0 1 1    True if unordered, greater than, or equal
  FCMP_ULT = 12,  ///< 1 1 0 0    True if unordered or less than
  FCMP_ULE = 13,  ///< 1 1 0 1    True if unordered, less than, or equal
  FCMP_UNE = 14,  ///< 1 1 1 0    True if unordered or not equal
  FCMP_TRUE = 15, ///< 1 1 1 1    Always true (always folded)
  FIRST_FCMP_PREDICATE = FCMP_FALSE,
  LAST_FCMP_PREDICATE = FCMP_TRUE,
  BAD_FCMP_PREDICATE = FCMP_TRUE + 1,
  ICMP_EQ = 32,  ///< equal
  ICMP_NE = 33,  ///< not equal
  ICMP_UGT = 34, ///< unsigned greater than
  ICMP_UGE = 35, ///< unsigned greater or equal
  ICMP_ULT = 36, ///< unsigned less than
  ICMP_ULE = 37, ///< unsigned less or equal
  ICMP_SGT = 38, ///< signed greater than
  ICMP_SGE = 39, ///< signed greater or equal
  ICMP_SLT = 40, ///< signed less than
  ICMP_SLE = 41, ///< signed less or equal
  FIRST_ICMP_PREDICATE = ICMP_EQ,
  LAST_ICMP_PREDICATE = ICMP_SLE,
  BAD_ICMP_PREDICATE = ICMP_SLE + 1
};

#endif
