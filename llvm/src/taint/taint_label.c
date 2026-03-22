#include "taint/taint_label.h"
#include "taint/transport.h"
#include <linux/module.h>
#include <linux/sched.h>
#include <linux/string.h>
#include <linux/slab.h>

/**
 * @description: 初始化污点标签
 * @param {TaintLabel**} label 存储标签指针的地址
 * @param {u8} label_type 标签的类型
 * @return {int} 如果成功则返回0，否则返回对应的错误码
 */
int taint_label_init(TaintLabel **label, u8 label_type) {
  // 我们一个
  // label相对较小，为性能考虑，尽量要求在物理内存上顺序存放，因此选择kmalloc
  TaintLabel *_label = (TaintLabel *)kmalloc(sizeof(TaintLabel), GFP_KERNEL);
  if (!_label) {
    TAINT_ERR("taint_label_init: fail to malloc taint label\n");
    return -ENOMEM;
  }
  _label->type = label_type;
  // 初始化结束，返回结果
  *label = _label;
  return 0;
}

/**
 * @description: 释放污点标签
 * @param {TaintLabel**} label 存储标签指针的地址
 * @return {}
 */
void taint_label_free(TaintLabel **label) {
  if (label && *label) {
    kfree(*label);
    *label = (TaintLabel *)NULL;
  }
}

void taint_label_print(TaintLabel *label) {
  if (label) {
    TAINT_INFO("Label: { \n"
               "\tlabel->type = %d, \n"
               "\tlabel->bar_id = %llu, \n"
               "\tlabel->io_addr = %#x, \n"
               "label->times = %llu\n}\n",
               label->type, label->bar_id, label->io_addr, label->times);
  }
}

/**
 * @description: 初始化标签污点表项
 * @param {TaintTableEntry**} entry 存储污点表表项指针的地址
 * @param {u64} index 当前entry的index，全局唯一
 * @return {int} 如果正常就返回0，反之返回错误码
 */
int taint_table_entry_init(TaintTableEntry **entry, u64 index) {
  int ret = 0;
  TaintTableEntry *_entry = (TaintTableEntry *)kmalloc(sizeof(TaintTableEntry), GFP_KERNEL);
  if (!_entry) {
    TAINT_ERR("table_entry_init: fail to malloc entry\n");
    return -ENOMEM;
  }

  _entry->index = index;
  _entry->label_cnt = 0;
  _entry->label_size = 0;
  _entry->label_list = (TaintLabel *)NULL;

  *entry = _entry;
  return ret;
}

/**
 * @description: 释放污点标签表项
 * @param {TaintTableEntry**} entry TaintTable指针的地址
 * @return {}
 */
void taint_table_entry_free(TaintTableEntry **entry) {
  if (entry && *entry) {
    kfree(*entry);
    *entry = (TaintTableEntry *)NULL;
  }
}

/**
 * @description: 为label_list分配更多内存，如果当前label_size >
 * label_cnt的话，就不会分配新的，反之就会在当前基础上多分配LABEL_LIST_ALLOC_SIZE个
 * @param {TaintTableEntry*} entry
 * @return {int} 成功返回0，失败返回错误码
 */
int taint_table_entry_label_list_alloc(TaintTableEntry *entry) {
  int ret = 0;
  if (!entry) {
    TAINT_ERR("table_entry_label_list_alloc: entry is null\n");
    ret = -EINVAL;
    goto failed;
  }

  if (!entry->label_list) {
    // 如果这是第一次分配
    entry->label_list = (TaintLabel *)kmalloc(LABEL_LIST_ALLOC_SIZE * sizeof(TaintLabel), GFP_KERNEL);
    if (!entry->label_list) {
      // 如果分配失败
      TAINT_ERR("table_entry_label_list_alloc: fail to malloc entry->label_list\n");
      ret = -ENOMEM;
      goto failed;
    }
    entry->label_size = LABEL_LIST_ALLOC_SIZE;
  } else {
    // 如果之前有分配过
    if (entry->label_cnt >= entry->label_size) {
      // 如果需要分配新的
      // 更新需要分配的 size
      entry->label_size += LABEL_LIST_ALLOC_SIZE;
      TaintLabel *tmp = (TaintLabel *)krealloc(entry->label_list, entry->label_size, GFP_KERNEL);
      if (!tmp) {
        TAINT_ERR("table_entry_label_list_alloc: fail to realloc "
                  "entry->label_list\n");
        ret = -ENOMEM;
        goto failed;
      }
      entry->label_list = tmp;
    }
  }
failed:
  return ret;
}

/**
 * @description: 向表项中添加污点标签
 * @param {TaintTableEntry*} entry
 * @param {TaintLabel*} label
 * @return {int} 成功返回0，失败返回错误码
 */
int taint_table_entry_add_label(TaintTableEntry *entry, TaintLabel *label) {
  int ret = 0;
  // 先检查一下传入的参数
  if (!entry || !label) {
    TAINT_ERR("table_entry_add_label: entry or label is null\n");
    ret = -EINVAL;
    goto failed;
  }
  // 扩展entry的label_list
  ret = taint_table_entry_label_list_alloc(entry);
  if (ret < 0)
    goto failed;

  // 将 label 加入到label_list中
  memcpy(&entry->label_list[entry->label_cnt], label, sizeof(TaintLabel));
  entry->label_cnt++;

failed:
  return ret;
}

void taint_table_entry_print(TaintTableEntry *entry) {
  if (entry) {
    TAINT_INFO("TaintTableEntry: { \n"
               "\tentry->index = %llu, \n"
               "\tentry->label_cnt = %u, \n"
               "\tentry->label_size = %u, \n"
               "entry->label_list = %p\n}\n",
               entry->index, entry->label_cnt, entry->label_size, entry->label_list);
    for (size_t i = 0; i < entry->label_cnt; i++) {
      taint_label_print(&entry->label_list[i]);
    }
  }
}

int taint_table_entry_serialize(TaintTableEntry *entry, u8 **buffer){
  int ret = 0;
  u8 *json_buffer = NULL;
  int buffer_size = 0;
  int current_pos = 0;
  int needed_size = 0;
  
  if (!entry || !buffer) {
    TAINT_ERR("taint_table_entry_serialize: entry or buffer is null\n");
    return -EINVAL;
  }
  
  // 估算所需的缓冲区大小
  // 基础JSON结构 + 每个label的字段 + 一些额外空间
  needed_size = 512 + (entry->label_cnt * 256);
  
  // 分配初始缓冲区
  json_buffer = (u8 *)kmalloc(needed_size, GFP_KERNEL);
  if (!json_buffer) {
    TAINT_ERR("taint_table_entry_serialize: fail to allocate buffer\n");
    return -ENOMEM;
  }
  
  // 开始构建JSON字符串
  current_pos += snprintf((char *)(json_buffer + current_pos), 
                         needed_size - current_pos,
                         "{\n  \"index\": %llu,\n  \"label_cnt\": %u,\n  \"label_size\": %u,\n  \"labels\": [\n",
                         entry->index, entry->label_cnt, entry->label_size);
  
  // 序列化每个标签
  for (u32 i = 0; i < entry->label_cnt; i++) {
    TaintLabel *label = &entry->label_list[i];
    
    // 检查缓冲区空间是否足够
    if (current_pos + 200 > needed_size) {
      // 重新分配更大的缓冲区
      u8 *new_buffer = (u8 *)kmalloc(needed_size * 2, GFP_KERNEL);
      if (!new_buffer) {
        TAINT_ERR("taint_table_entry_serialize: fail to reallocate buffer\n");
        kfree(json_buffer);
        return -ENOMEM;
      }
      memcpy(new_buffer, json_buffer, current_pos);
      kfree(json_buffer);
      json_buffer = new_buffer;
      needed_size *= 2;
    }
    
    // 添加标签的JSON表示
    current_pos += snprintf((char *)(json_buffer + current_pos),
                           needed_size - current_pos,
                           "    {\n      \"type\": %u,\n      \"bar_id\": %llu,\n      \"io_addr\": %llu,\n      \"times\": %llu\n    }%s\n",
                           label->type, label->bar_id, label->io_addr, label->times,
                           (i < entry->label_cnt - 1) ? "," : "");
  }
  
  // 结束JSON字符串
  current_pos += snprintf((char *)(json_buffer + current_pos),
                         needed_size - current_pos,
                         "  ]\n}");
  
  // 确保字符串以null结尾
  if (current_pos < needed_size) {
    json_buffer[current_pos] = '\0';
  } else {
    TAINT_ERR("taint_table_entry_serialize: buffer overflow\n");
    kfree(json_buffer);
    return -ENOMEM;
  }
  
  // 返回结果
  *buffer = json_buffer;
  return current_pos;
}

/**
 * @description: 初始化TaintTable
 * @param {TaintTable**} taint_table TaintTable指针的地址
 * @return {int} 成功返回0，失败返回错误码
 */
int taint_table_init(TaintTable **taint_table) {
  TAINT_INFO("enter taint_table_init.\n");
  int ret = 0;
  struct xarray *tmp_array = (struct xarray *)NULL;
  TaintTable *_table = (TaintTable *)NULL;
  if (!taint_table) {
    ret = -EINVAL;
    TAINT_ERR("taint_table_init: taint_table is null\n");
    goto failed;
  }
  TAINT_INFO("taint_table_init: taint_table is not null\n");
  _table = (TaintTable *)kmalloc(sizeof(TaintTable), GFP_KERNEL);
  if (!_table) {
    ret = -ENOMEM;
    TAINT_ERR("taint_table_init: taint_table kmalloc failed\n");
    goto failed;
  }
  TAINT_INFO("taint_table_init: taint_table kmalloc success\n");
  atomic_set(&_table->entry_unique_id, 1);
  tmp_array = (struct xarray *)kmalloc(sizeof(struct xarray), GFP_KERNEL);
  if (!tmp_array) {
    ret = -ENOMEM;
    TAINT_ERR("taint_table_init: label xarray init failed\n");
    goto failed;
  }
  TAINT_INFO("taint_table_init: label xarray init success\n");
  // 初始化xarray
  xa_init_flags(tmp_array, XA_FLAGS_ALLOC);
  TAINT_INFO("taint_table_init: label xarray init_flags success\n");
  _table->labels = tmp_array;
  TAINT_INFO("leave taint_table_init.\n");
  // 将值写入到taint_table中
  *taint_table = _table;
  return ret;

failed:
  if (_table) {
    kfree(_table);
  }
  TAINT_INFO("leave taint_table_init failed.\n");
  return ret;
}

//
/**
 * @description: 从TaintTable中获取对应的 taint label
 * @param {TaintTable*} taint_table 污点标签表
 * @param {u64} index 污点标签的id
 * @return {TaintTableEntry*}
 * 成功就返回污点标签的id为index的TaintTableEntry*，失败就返回NULL
 */
TaintTableEntry *taint_table_get_entry(TaintTable *taint_table, u64 index) {
  if (!taint_table) {
    TAINT_ERR("taint_table_get: taint_table is null\n");
    return (TaintTableEntry *)NULL;
  }

  if (!taint_table->labels) {
    TAINT_ERR("taint_table_get: taint_table->labels is null\n");
    return (TaintTableEntry *)NULL;
  }

  TaintTableEntry *entry = (TaintTableEntry *)xa_load(taint_table->labels, index);
  return entry;
}

/**
 * @description: 向TaintTable中加入taint table
 * entry，如果entry->index对应的键已经存在于xarray中了，那么我们就会直接替换对应的值
 * @param {TaintTable*} taint_table 要修改的TaintTable指针
 * @param {TaintTableEntry*} entry 要新添加的TaintTableEntry指针
 * @param {TaintTableEntry**} old_entry
 * 如果原本index相同的地方已经存在entry，那么被替换出的旧的entry指针的地址
 * @return {int}
 */
int taint_table_add_entry(TaintTable *taint_table, TaintTableEntry *entry, TaintTableEntry **old_entry) {
  int ret = 0;
  struct xarray *xa = (struct xarray *)NULL;
  TaintTableEntry *tmp_old_entry = (TaintTableEntry *)NULL;
  if (!taint_table || !entry) {
    TAINT_ERR("taint_table_get: taint_table or entry is null\n");
    ret = -EINVAL;
    goto failed;
  }
  xa = taint_table->labels;
  if (!xa) {
    TAINT_ERR("taint_table_get: taint_table->labels is null\n");
    ret = -EINVAL;
    goto failed;
  }
  // 向xarray中存储数据
  tmp_old_entry = (TaintTableEntry *)xa_store(xa, entry->index, entry, GFP_KERNEL);
  if (xa_err(tmp_old_entry)) {
    // 处理错误
    ret = xa_err(tmp_old_entry);
    printk(KERN_ERR "taint_table_get: xa_store failed %d\n", ret);
    goto failed;
  }
  if (tmp_old_entry == NULL) {
    // 如果我们存入的时候，对应的index还不存在于xarray中，那么此时我们需要增加一下entry_unique_id的值
    atomic_inc(&taint_table->entry_unique_id);
  }
  // 如果传入了old_entry的指针的话，就将原本这个index上有的entry传递回去
  if (old_entry) {
    *old_entry = tmp_old_entry;
  }
failed:
  return ret;
}

/**
 * @description: 在taint_table中创建一个新的entry，entry的index是全局唯一的
 * @param {TaintTable*} taint_table
 * @return {taint_label_t} 如果成功则返回新创建的污点标签id，如果失败则返回0
 */
taint_label_t taint_table_create_entry(TaintTable *taint_table) {
  int ret = 0;
  struct xarray *xa = (struct xarray *)NULL;
  TaintTableEntry *entry = (TaintTableEntry *)NULL;
  TaintTableEntry *tmp_old_entry = (TaintTableEntry *)NULL;
  if (!taint_table) {
    TAINT_ERR("taint_table_create_entry: taint_table is null.\n");
    return 0;
  }
  xa = taint_table->labels;
  if (!xa) {
    TAINT_ERR("taint_table_create_entry: taint_table->labels is null\n");
    return 0;
  }
  // 准备开始创建entry并加入到xarray中

  // 先获取entry_unique_id的值
  int unique_id = atomic_read(&taint_table->entry_unique_id);
  // 初始化table entry
  ret = taint_table_entry_init(&entry, unique_id);
  if (ret < 0) {
    TAINT_ERR("taint_table_create_entry: taint_table_entry_init failed with code %d", ret);
    goto failed;
  }
  // 向xarray中存储数据
  // xa_store会自带锁，所以我们无需对锁进行管理
  tmp_old_entry = (TaintTableEntry *)xa_store(xa, entry->index, entry, GFP_KERNEL);
  if (xa_err(tmp_old_entry)) {
    // 处理错误
    ret = xa_err(tmp_old_entry);
    printk(KERN_ERR "taint_table_get: xa_store failed %d\n", ret);
    goto failed;
  }
  if (tmp_old_entry == NULL) {
    // 如果我们存入的时候，对应的index还不存在于xarray中，那么此时我们需要增加一下entry_unique_id的值
    atomic_inc(&taint_table->entry_unique_id);
  } else {
    // 反之，如果不是NULL，那么说明我们的entry->index已经存在于xarray中了
    // 此时，我们就认定创建entry失败了
    goto failed;
  }
  // 到这里，说明已经将entry成功存储到xarray中了
  // 我们只用返回该entry对应的index就可以
  return entry->index;

failed:
  if (entry) {
    taint_table_entry_free(&entry);
  }
  return 0;
}

/**
 * @description: 向TaintTable中加入taint label,
 * 如果index对应的entry已经存在，则做一个类似union的操作,如果index对应的entry不存在，
 * 则初始化一个新的entry并加入到taint table中
 * @param {TaintTable*} taint_table 要操作的污点标签表
 * @param {taint_label_t} index 要加入的label id
 * @param {TaintLabel*} label 要加入的污点标签
 * @return {int} 成功则返回0，失败则返回错误码
 */
int taint_table_add_label(TaintTable *taint_table, taint_label_t index, TaintLabel *label) {
  int ret = 0;
  TaintTableEntry *entry = (TaintTableEntry *)NULL;
  bool init_entry = false;
  if (!taint_table || !label) {
    TAINT_ERR("taint_table_get: taint_table or label is null\n");
    ret = -EINVAL;
    goto failed;
  }
  // 先检查index对应的entry是否已经存在
  entry = taint_table_get_entry(taint_table, index);
  if (!entry) {
    init_entry = true;
    // 如果index对应的entry并不存在
    // 那么我们就初始化一个新的entry
    ret = taint_table_entry_init(&entry, index);
    if (ret < 0)
      goto failed;
  }
  // 现在我们已经新建/获取到了对应的entry
  // 下一步就是向entry中添加label，添加的时候自动使用union操作
  ret = taint_table_entry_add_label(entry, label);
  if (ret < 0)
    goto failed;
  if (init_entry) {
    // 如果这个entry是新建的，那么我们就将其添加到taint table中
    ret = taint_table_add_entry(taint_table, entry, (TaintTableEntry **)NULL);
    if (ret < 0)
      goto failed;
  }
  return ret;
failed:
  if (entry) {
    taint_table_entry_free(&entry);
  }
  return ret;
}

void taint_table_print_by_label(TaintTable *taint_table, taint_label_t label){
  if(!taint_table){
    TAINT_ERR("taint_table_print_by_label: taint_table is null\n");
    return;
  }
  if(!label){
    TAINT_ERR("taint_table_print_by_label: label is 0\n");
    return;
  }
  TaintTableEntry *entry = taint_table_get_entry(taint_table, label);
  taint_table_entry_print(entry);
}

// =====================================
//    Addr Label Map 相关方法
// =====================================

// 定义 interval tree 的辅助宏
#define START(node) ((node)->start)
#define LAST(node) ((node)->last)

// Interval tree 宏定义
INTERVAL_TREE_DEFINE(struct taint_interval_node, rb, u64, __subtree_last, START, LAST, static inline, taint_interval)

/**
 * @description: 初始化 AddrLabelMapInterval
 * @param {AddrLabelMapInterval**} map 要初始化的 map 的指针的地址
 * @return {int} 成功返回 0，失败返回错误码
 */
int addr_label_map_interval_init(AddrLabelMapInterval **map) {
  if (!map) {
    TAINT_ERR("addr_label_map_interval_init: map is null.\n");
    return -EINVAL;
  }

  AddrLabelMapInterval *_map = kmalloc(sizeof(AddrLabelMapInterval), GFP_KERNEL);
  if (!_map) {
    TAINT_ERR("addr_label_map_interval_init: kmalloc failed.\n");
    return -ENOMEM;
  }

  // 初始化 interval tree
  _map->root = RB_ROOT_CACHED;
  spin_lock_init(&_map->lock);

  *map = _map;
  return 0;
}

/**
 * @description: 释放 AddrLabelMapInterval
 * @param {AddrLabelMapInterval**} map 待释放的 map 指针的地址
 * @return {}
 */
void addr_label_map_interval_free(AddrLabelMapInterval **map) {
  if (!map || !*map) {
    return;
  }

  AddrLabelMapInterval *_map = *map;
  struct taint_interval_node *node, *next;

  spin_lock(&_map->lock);

  // 遍历并释放所有节点
  rbtree_postorder_for_each_entry_safe(node, next, &_map->root.rb_root, rb) { kfree(node); }

  spin_unlock(&_map->lock);

  kfree(_map);
  *map = NULL;
}

/**
 * @description: 设置地址范围的污点标签
 * @param {AddrLabelMapInterval*} map 待操作的 map 指针
 * @param {const void*} addr 起始地址
 * @param {taint_label_t} label 污点标签
 * @param {u64} size 大小
 * @return {int} 成功返回 0，失败返回错误码
 */
int addr_label_map_interval_set(AddrLabelMapInterval *map, const void *addr, taint_label_t label, u64 size) {
  struct taint_interval_node *node;
  u64 start, end;

  if (!map) {
    TAINT_ERR("addr_label_map_interval_set: map is null.\n");
    return -EINVAL;
  }
  if (!addr) {
    TAINT_ERR("addr_label_map_interval_set: addr is null.\n");
    return -EINVAL;
  }
  if (!label) {
    TAINT_ERR("addr_label_map_interval_set: label is null.\n");
    return -EINVAL;
  }
  if (!size) {
    TAINT_ERR("addr_label_map_interval_set: size is 0.\n");
    return -EINVAL;
  }

  start = (u64)addr;
  end = start + size - 1; // last 是包含的

  // 检查溢出
  if (end < start) {
    TAINT_ERR("addr_label_map_interval_set: address overflow.\n");
    return -EINVAL;
  }

  // 分配新节点
  node = kmalloc(sizeof(struct taint_interval_node), GFP_KERNEL);
  if (!node) {
    TAINT_ERR("addr_label_map_interval_set: kmalloc failed.\n");
    return -ENOMEM;
  }

  node->start = start;
  node->last = end;
  node->label = label;

  spin_lock(&map->lock);

  // 可选：删除重叠的旧区间（替换策略）
  // 这里为了简单起见，我们允许重叠，查询时返回第一个匹配的

  // 插入新节点
  taint_interval_insert(node, &map->root);

  spin_unlock(&map->lock);

  TAINT_INFO("addr_label_map_interval_set: set [%llx-%llx] -> label %lld\n", start, end, label);

  return 0;
}

/**
 * @description: 根据地址获取污点标签
 * @param {AddrLabelMapInterval*} map 待查询的 map
 * @param {const void*} addr 要查询的地址
 * @return {taint_label_t} 成功返回污点标签，失败返回 0
 */
taint_label_t addr_label_map_interval_get(AddrLabelMapInterval *map, const void *addr) {
  struct taint_interval_node *node;
  taint_label_t label = 0;
  u64 target;

  if (!map) {
    return 0;
  }
  if (!addr) {
    return 0;
  }

  target = (u64)addr;

  spin_lock(&map->lock);

  // 查询包含目标地址的区间
  node = taint_interval_iter_first(&map->root, target, target);
  if (node) {
    label = node->label;
  }

  spin_unlock(&map->lock);

  return label;
}

/**
 * @description: 删除地址范围的映射
 * @param {AddrLabelMapInterval*} map 待操作的 map
 * @param {const void*} addr 起始地址
 * @param {u64} size 大小
 * @return {int} 成功返回 0，失败返回错误码
 */
int addr_label_map_interval_del(AddrLabelMapInterval *map, const void *addr, u64 size) {
  struct taint_interval_node *node, *next;
  u64 start, end;
  int removed = 0;

  if (!map || !addr || !size) {
    return -EINVAL;
  }

  start = (u64)addr;
  end = start + size - 1;

  if (end < start) {
    return -EINVAL;
  }

  spin_lock(&map->lock);

  // 查找并删除所有与 [start, end] 重叠的区间
  node = taint_interval_iter_first(&map->root, start, end);
  while (node) {
    next = taint_interval_iter_next(node, start, end);
    taint_interval_remove(node, &map->root);
    kfree(node);
    removed++;
    node = next;
  }

  spin_unlock(&map->lock);

  TAINT_INFO("addr_label_map_interval_del: removed %d intervals\n", removed);

  return 0;
}

/**
 * @description: 根据单个地址删除映射
 * @param {AddrLabelMapInterval*} map 待操作的 map
 * @param {const void*} addr 要删除的地址
 * @return {int} 成功返回 0，失败返回错误码
 */
int addr_label_map_interval_del_by_addr(AddrLabelMapInterval *map, const void *addr) {
  struct taint_interval_node *node;
  u64 target;

  if (!map || !addr) {
    return -EINVAL;
  }

  target = (u64)addr;

  spin_lock(&map->lock);

  // 查找包含该地址的区间
  node = taint_interval_iter_first(&map->root, target, target);
  if (node) {
    taint_interval_remove(node, &map->root);
    kfree(node);
  }

  spin_unlock(&map->lock);

  return 0;
}

/**
 * @description: 获取地址范围内所有污点标签的列表
 * @param {AddrLabelMapInterval*} map 待查询的 map
 * @param {const void*} addr 起始地址
 * @param {u64} size 大小
 * @param {taint_label_t*} labels 输出参数，存储找到的所有标签
 * @param {int} max_labels labels 数组的最大容量
 * @return {int} 实际找到的标签数量，失败返回负数
 */
int addr_label_map_interval_get_all_labels(AddrLabelMapInterval *map, const void *addr, u64 size, taint_label_t *labels, int max_labels) {
  struct taint_interval_node *node;
  u64 start, end;
  int count = 0;

  if (!map || !addr || !size || !labels || max_labels <= 0) {
    return -EINVAL;
  }

  start = (u64)addr;
  end = start + size - 1;

  if (end < start) {
    return -EINVAL;
  }

  spin_lock(&map->lock);

  // 遍历所有与 [start, end] 重叠的区间
  node = taint_interval_iter_first(&map->root, start, end);
  while (node && count < max_labels) {
    // 检查是否已经存在（去重）
    int found = 0;
    for (int i = 0; i < count; i++) {
      if (labels[i] == node->label) {
        found = 1;
        break;
      }
    }

    if (!found) {
      labels[count++] = node->label;
    }

    node = taint_interval_iter_next(node, start, end);
  }

  spin_unlock(&map->lock);

  return count;
}

/**
 * @description: 复制污点标签（从 src 到 dst）
 * @param {AddrLabelMapInterval*} map 待操作的 map
 * @param {const void*} src 源地址
 * @param {const void*} dst 目标地址
 * @param {u64} size 大小
 * @return {int} 成功返回 0，失败返回错误码
 */
int addr_label_map_interval_copy(AddrLabelMapInterval *map, const void *src, const void *dst, u64 size) {
  struct taint_interval_node *node;
  u64 src_start, src_end, dst_start;

  // 临时存储待复制的区间信息（最多 256 个）
  struct {
    u64 start;
    u64 last;
    taint_label_t label;
  } copy_list[256];
  int copy_count = 0;

  if (!map || !src || !dst || !size) {
    return -EINVAL;
  }

  src_start = (u64)src;
  src_end = src_start + size - 1;
  dst_start = (u64)dst;

  if (src_end < src_start) {
    return -EINVAL;
  }

  spin_lock(&map->lock);

  // 第一步：收集所有需要复制的区间信息
  node = taint_interval_iter_first(&map->root, src_start, src_end);
  while (node && copy_count < 256) {
    // 计算重叠部分
    u64 overlap_start = node->start > src_start ? node->start : src_start;
    u64 overlap_end = node->last < src_end ? node->last : src_end;

    // 计算在目标地址中的偏移
    u64 offset = overlap_start - src_start;
    copy_list[copy_count].start = dst_start + offset;
    copy_list[copy_count].last = copy_list[copy_count].start + (overlap_end - overlap_start);
    copy_list[copy_count].label = node->label;
    copy_count++;

    node = taint_interval_iter_next(node, src_start, src_end);
  }

  spin_unlock(&map->lock);

  // 第二步：创建新节点并插入（不持有锁，避免死锁）
  for (int i = 0; i < copy_count; i++) {
    struct taint_interval_node *new_node;

    new_node = kmalloc(sizeof(struct taint_interval_node), GFP_KERNEL);
    if (!new_node) {
      TAINT_ERR("addr_label_map_interval_copy: kmalloc failed at %d/%d.\n", i, copy_count);
      return -ENOMEM;
    }

    new_node->start = copy_list[i].start;
    new_node->last = copy_list[i].last;
    new_node->label = copy_list[i].label;

    spin_lock(&map->lock);
    taint_interval_insert(new_node, &map->root);
    spin_unlock(&map->lock);
  }

  return 0;
}

// =====================================
//    对之前的api进行包装，提供更易用的api
// =====================================

/**
 * @description:
 * 在污点表中创建一个新的污点entry，会自动分配index，并且返回该index，提供了访问的handler
 * @param {TaintTable*} taint_table
 * @return {taint_label_t}
 * 如果分配成功，就返回新分配的污点标签的id；若分配失败，就返回0
 */
taint_label_t __create_taint_label(TaintTable *taint_table) {
  if (!taint_table) {
    TAINT_ERR("__create_taint_label: taint_table is null\n");
    return 0;
  }
  return taint_table_create_entry(taint_table);
}

/**
 * @description:
 * 在污点表中创建一个新的IO污点entry，会自动分配index，并且返回该index，提供了访问的handler
 * @param {TaintTable*} taint_table
 * @return {taint_label_t}
 * 如果分配成功，就返回新分配的污点标签的id；若分配失败，就返回0
 */
taint_label_t __create_taint_label_io(TaintTable *taint_table) {
  if (!taint_table) {
    TAINT_ERR("__create_taint_label: taint_table is null\n");
    return 0;
  }
  taint_label_t label = taint_table_create_entry(taint_table);
  if (!label) {
    TAINT_ERR("__create_taint_label_io: taint_table_create_entry() -> label "
              "== 0.\n");
    return 0;
  }
  // 开始进行针对 IO Label 的特殊处理
  TaintTableEntry *entry = taint_table_get_entry(taint_table, label);
  if (!entry) {
    TAINT_ERR("__create_taint_label_io: taint_table_get_entry() -> entry == NULL.\n");
    return 0;
  }

  // 初始化一个label
  TaintLabel *io_label = (TaintLabel *)kmalloc(sizeof(TaintLabel), GFP_KERNEL);
  if (!io_label) {
    TAINT_ERR("__create_taint_label_io: kmalloc() -> io_label == NULL.\n");
    return 0;
  }
  io_label->type = TAINT_LABEL_TYPE_IO;
  io_label->bar_id = 0;
  io_label->io_addr = 0;
  io_label->times = 0;

  // 从共享内存中获取io_addr和times
  u64 shm_bar_id = 0;
  u64 shm_io_addr = 0;
  u64 shm_times = 0;
  int rc = taint_transport_get_io_info(&shm_bar_id, &shm_io_addr, &shm_times);
  if (rc == 0) {
    io_label->bar_id = shm_bar_id;
    io_label->io_addr = shm_io_addr;
    io_label->times = shm_times;
  }

  TAINT_INFO("__create_taint_label_io: shm_bar_id = %llu, shm_io_addr = %#x, shm_times = %llu\n", shm_bar_id, (void *)shm_io_addr, shm_times);

  // 将io_label加入到entry中
  int ret = taint_table_entry_add_label(entry, io_label);
  if (ret < 0) {
    TAINT_ERR("__create_taint_label_io: taint_table_entry_add_label() -> ret < 0.\n");
    kfree(io_label);
    return 0;
  }

  return label;
}

/**
 * @description: 将两个污点标签进行合并
 * @return {taint_label_t} 如果成功，则返回合并后的污点标签id；失败则返回0
 */
taint_label_t __union_taint_labels(TaintTable *taint_table, taint_label_t l1, taint_label_t l2) {
  int ret = 0;
  if (!taint_table) {
    TAINT_ERR("__union_taint_labels: taint_table is null.\n");
    return 0;
  }

  if (l1 == 0 && l2 == 0) {
    return 0;
  } else if (l1 != 0 && l2 == 0) {
    return l1;
  } else if (l1 == 0 && l2 != 0) {
    return l2;
  }

  // 如果l1和l2都不为0，那么就要进行合并
  // step1 获取l1, l2对应的TaintTableEntry对象
  TaintTableEntry *entry1 = taint_table_get_entry(taint_table, l1);
  if (!entry1) {
    TAINT_ERR("__union_taint_labels: taint_table_get_entry() -> entry1 == NULL.\n");
    return 0;
  }
  TaintTableEntry *entry2 = taint_table_get_entry(taint_table, l2);
  if (!entry2) {
    TAINT_ERR("__union_taint_labels: taint_table_get_entry() -> entry2 == NULL.\n");
    return 0;
  }
  // step2 新建一个污点标签
  taint_label_t union_label = taint_table_create_entry(taint_table);
  if (!union_label) {
    TAINT_ERR("__union_taint_labels: taint_table_create_entry() -> union_label "
              "== 0.\n");
    return 0;
  }

  // step3 将label1，label2的污点信息都融合到新建的污点标签中
  for (u32 i = 0; i < entry1->label_cnt; i++) {
    ret = taint_table_add_label(taint_table, union_label, &entry1->label_list[i]);
    if (ret < 0) {
      TAINT_ERR("__union_taint_labels: union label1 and union_label by calling "
                "taint_table_add_label() failed with %d\n",
                ret);
    }
  }
  for (u32 j = 0; j < entry2->label_cnt; j++) {
    ret = taint_table_add_label(taint_table, union_label, &entry2->label_list[j]);
    if (ret < 0) {
      TAINT_ERR("__union_taint_labels: union label2 and union_label by calling "
                "taint_table_add_label() failed with %d\n",
                ret);
    }
  }
  // 合并好之后，直接返回对应的union_label即可
  return union_label;
}

taint_label_t __get_union_taint_label(TaintTable *taint_table, AddrLabelMap *map, const void *addr, u64 size) {
  taint_label_t labels[UNION_LOAD_LABEL_MAX]; // 最多收集 UNION_LOAD_LABEL_MAX
                                              // 个不同的标签
  int label_count;
  taint_label_t unioned_label = 0;

  if (!taint_table) {
    TAINT_ERR("__get_union_taint_label: taint_table is null.\n");
    return 0;
  }

  if (!map) {
    TAINT_ERR("__get_union_taint_label: map is null.\n");
    return 0;
  }

  if (!addr) {
    TAINT_ERR("__get_union_taint_label: addr is null.\n");
    return 0;
  }

  if (!size) {
    TAINT_ERR("__get_union_taint_label: size is 0.\n");
    return 0;
  }

  // 使用 interval tree 高效获取所有相关标签
  label_count = addr_label_map_interval_get_all_labels(map, addr, size, labels, 256);
  if (label_count < 0) {
    TAINT_ERR("__get_union_taint_label: get_all_labels failed.\n");
    return 0;
  }

  // 如果没有标签，返回 0
  if (label_count == 0) {
    return 0;
  }

  // 依次 union 所有标签
  unioned_label = labels[0];
  for (int i = 1; i < label_count; i++) {
    unioned_label = __union_taint_labels(taint_table, unioned_label, labels[i]);
  }

  return unioned_label;
}

/**
 * @description: 从map中获取addr对应的污点标签id
 * @param {AddrLabelMap*} map 要查询的map
 * @param {const void*} addr 要查询的地址
 * @return {taint_label_t} 如果成功则返回addr对应的污点标签id；失败则返回0
 */
taint_label_t __get_taint_label(AddrLabelMap *map, const void *addr) {
  if (!map) {
    TAINT_ERR("__get_taint_label: map is null.\n");
    return 0;
  }
  if (!addr) {
    TAINT_ERR("__get_taint_label: addr is null.\n");
    return 0;
  }

  return addr_label_map_interval_get(map, addr);
}

/**
 * @description: 在map中，建立addr与label的映射，将地址与污点标签绑定
 * @param: {AddrLabelMap*} map 待操作的map
 * @param: {const void *} addr 待绑定的地址
 * @param: {taint_label_t} label 待绑定的污点标签id
 * @return {}
 */
void __set_taint_label(AddrLabelMap *map, const void *addr, taint_label_t label, u64 size) {
  int ret = addr_label_map_interval_set(map, addr, label, size);
  if (ret < 0) {
    TAINT_ERR("__set_taint_label: addr_label_map_interval_set() -> %d\n", ret);
  }
}

/**
 * @description: 将addr对应的taint label从map中删除，实现解绑操作
 * @param {AddrLabelMap} *map
 * @param {void} *addr
 * @return {*}
 */
void __unbind_taint_label(AddrLabelMap *map, const void *addr) {
  int ret = addr_label_map_interval_del_by_addr(map, addr);
  if (ret < 0) {
    TAINT_ERR("__unbind_taint_label: addr_label_map_del_by_addr() -> %d\n", ret);
  }
}

void __memcopy_label(AddrLabelMap *map, const void *src, const void *dst, u64 size) {
  int ret;

  if (!map) {
    TAINT_ERR("__memcopy_label: map is null.\n");
    return;
  }

  if (!src) {
    TAINT_ERR("__memcopy_label: src is null.\n");
    return;
  }

  if (!dst) {
    TAINT_ERR("__memcopy_label: dst is null.\n");
    return;
  }

  if (!size) {
    TAINT_ERR("__memcopy_label: size is 0.\n");
    return;
  }

  // 使用 interval tree 的高效复制功能
  ret = addr_label_map_interval_copy(map, src, dst, size);
  if (ret < 0) {
    TAINT_ERR("__memcopy_label: interval_copy failed with %d.\n", ret);
  }
}