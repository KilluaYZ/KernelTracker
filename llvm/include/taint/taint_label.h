#ifndef TAINT_LABEL_H
#define TAINT_LABEL_H

#include "taint/taint_utils.h"
#include <linux/atomic.h>
#include <linux/init.h>
#include <linux/interval_tree_generic.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/rbtree.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/types.h>
#include <linux/vmalloc.h>
#include <linux/xarray.h>

#include "taint/taint_utils.h"
#include <linux/interval_tree_generic.h>
#include <linux/rbtree.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/types.h>

// 这个其实就是变量的addr
typedef u64 taint_label_t;

// 来自IO空间
#define TAINT_LABEL_TYPE_IO 1
// 来自DMA空间
#define TAINT_LABEL_TYPE_DMA 2
// 来自用户空间
#define TAINT_LABEL_TYPE_USER 4
// 来自模块参数
#define TAINT_LABEL_TYPE_ARG 8

// 定义一个污点标签
typedef struct TaintLabel {
  // 污点类型
  u8 type;
  // IO类型
  // 来自于哪一个 bar
  u64 bar_id;
  // 来自于哪一个 addr
  u64 io_addr;
  // 来自第几次读入
  u64 times;
  // TODO
  // DMA 类型
  // 内核模块参数类型
  // 用户空间类型
} TaintLabel;

// taint label的初始化函数
int taint_label_init(TaintLabel **label, u8 label_type);

// taint label的释放函数
void taint_label_free(TaintLabel **_label);

// taint label的打印函数
void taint_label_print(TaintLabel *label);

// 定义污点标签表的表项
typedef struct TaintTableEntry {
  // 当前表项的id
  u64 index;
  // 当前表项中存在的所有污点标签
  // 这里我们使用最简单的数组方式存储
  // 标签个数
  u32 label_cnt;
  // 标签总个数
  u32 label_size;
  // 标签列表
  TaintLabel *label_list;
} TaintTableEntry;

// 初始化标签污点表项
int taint_table_entry_init(TaintTableEntry **entry, u64 index);
// 释放污点标签表项
void taint_table_entry_free(TaintTableEntry **entry);

// 每次分配 label 的个数
#define LABEL_LIST_ALLOC_SIZE 3
// 为label_list分配更多内存
int taint_table_entry_label_list_alloc(TaintTableEntry *entry);

// 向表项中添加污点标签
int taint_table_entry_add_label(TaintTableEntry *entry, TaintLabel *label);

// 打印污点标签表项
void taint_table_entry_print(TaintTableEntry *entry);

// 序列化和反序列化函数
int taint_table_entry_serialize(TaintTableEntry *entry, u8 **buffer);

// 定义污点标签表
typedef struct TaintTable {
  // 污点标签表中的表项数
  atomic_t entry_unique_id;
  // 使用 xarray 来管理所有的 TaintLabel
  struct xarray *labels;
} TaintTable;

// 初始化TaintTable
int taint_table_init(TaintTable **taint_table);

// 从TaintTable中获取对应的 taint label
TaintTableEntry *taint_table_get_entry(TaintTable *taint_table, u64 index);

// 向TaintTable中加入taint table entry
int taint_table_add_entry(TaintTable *taint_table, TaintTableEntry *entry, TaintTableEntry **old_entry);

// 在TaintTable中创建一个新的entry
taint_label_t taint_table_create_entry(TaintTable *taint_table);

// 向TaintTable中加入taint label
int taint_table_add_label(TaintTable *taint_table, taint_label_t index, TaintLabel *label);

// 打印taint_label_t对应的污点标签
void taint_table_print_by_label(TaintTable *taint_table, taint_label_t label);


// AddrLabelMap 相关定义

// 定义一个区间节点，用于存储地址范围到污点标签的映射
struct taint_interval_node {
  struct rb_node rb;   // 红黑树节点
  u64 start;           // 起始地址（包含）
  u64 last;            // 结束地址（包含）
  u64 __subtree_last;  // interval tree 需要的字段
  taint_label_t label; // 污点标签
};

// 定义地址到污点标签的映射表（使用 interval tree）
typedef struct AddrLabelMapInterval {
  struct rb_root_cached root; // interval tree 的根节点
  spinlock_t lock;            // 保护 interval tree 的自旋锁
} AddrLabelMapInterval;

typedef struct AddrLabelMapInterval AddrLabelMap;

#define UNION_LOAD_LABEL_MAX 256

// 初始化映射表
int addr_label_map_interval_init(AddrLabelMapInterval **map);

// 释放映射表
void addr_label_map_interval_free(AddrLabelMapInterval **map);

// 设置地址范围的污点标签
int addr_label_map_interval_set(AddrLabelMapInterval *map, const void *addr, taint_label_t label, u64 size);

// 根据地址获取污点标签
taint_label_t addr_label_map_interval_get(AddrLabelMapInterval *map, const void *addr);

// 删除地址范围的映射
int addr_label_map_interval_del(AddrLabelMapInterval *map, const void *addr, u64 size);

// 根据单个地址删除映射
int addr_label_map_interval_del_by_addr(AddrLabelMapInterval *map, const void *addr);

// 获取地址范围内所有污点标签的列表（用于 union 操作）
// labels: 输出参数，存储找到的所有标签
// max_labels: labels 数组的最大容量
// 返回值: 实际找到的标签数量
int addr_label_map_interval_get_all_labels(AddrLabelMapInterval *map, const void *addr, u64 size, taint_label_t *labels, int max_labels);

// 复制污点标签（从 src 到 dst）
int addr_label_map_interval_copy(AddrLabelMapInterval *map, const void *src, const void *dst, u64 size);

// 对之前的api进行包装，提供更易用的api
taint_label_t __create_taint_label(TaintTable *taint_table);
taint_label_t __create_taint_label_io(TaintTable *taint_table);
taint_label_t __union_taint_labels(TaintTable *taint_table, taint_label_t l1, taint_label_t l2);
taint_label_t __get_taint_label(AddrLabelMap *map, const void *addr);
void __set_taint_label(AddrLabelMap *map, const void *addr, taint_label_t label, u64 size);
void __unbind_taint_label(AddrLabelMap *map, const void *addr);
taint_label_t __get_union_taint_label(TaintTable *taint_table, AddrLabelMap *map, const void *addr, u64 size);
void __memcopy_label(AddrLabelMap *map, const void *src, const void *dst, u64 size);
#endif