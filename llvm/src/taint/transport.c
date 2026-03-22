// 仅在内核环境下编译此实现
#include "taint/transport.h"

#ifdef __KERNEL__
// 内核空间API
int taint_transport_init_io_info_ring_buf(void) {
  int ret = 0;

  if ((ret = kerneltracker_shm_allocate(IO_INFO_RING_BUF_SIZE, IO_INFO_RING_REGION_ID)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_init_io_info_ring_buf: fail to allocate io info ring buf -> %d\n", ret);
    return ret;
  }
  size_t region_size = 0;
  if ((ret = kerneltracker_shm_get_size(IO_INFO_RING_REGION_ID, &region_size)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_init_io_info_ring_buf: fail to get io info ring buf size -> %d\n", ret);
    return ret;
  }

  KT_TRANSPORT_INFO("taint_transport_init_io_info_ring_buf: init io info ring buf success, region size = %zu\n",
                    region_size);
  return ret;
}
EXPORT_SYMBOL_GPL(taint_transport_init_io_info_ring_buf);

int taint_transport_get_io_info(u64 *bar_id, u64 *io_addr, u64 *times) {
  int ret = 0;
  _kerneltracker_ring_buf_item *item = NULL;

  if ((ret = kerneltracker_read_ring_buf(IO_INFO_RING_REGION_ID, &item)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_get_io_info: fail to read io info ring buf\n");
    return ret;
  }

  u64 *data_ptr = (u64 *)((char *)item + sizeof(_kerneltracker_ring_buf_item));

  *bar_id = data_ptr[0];
  *io_addr = data_ptr[1];
  *times = data_ptr[2];

  _kerneltracker_ring_buf_item_free(&item);
  KT_TRANSPORT_INFO("taint_transport_get_io_info: bar_id = %llu, io_addr = %#x, times = %llu\n", *bar_id,
                    (void *)(*io_addr), *times);
  return ret;
}
EXPORT_SYMBOL_GPL(taint_transport_get_io_info);

int taint_transport_clear_io_info_ring_buf(void) {
  // 内核态需要通过kerneltracker接口访问ring buffer
  // 这里需要添加一个kerneltracker_clear_ring_buf函数
  // 暂时返回-ENOSYS表示未实现
  KT_TRANSPORT_ERR("taint_transport_clear_io_info_ring_buf: not implemented in kernel space\n");
  return -ENOSYS;
}
EXPORT_SYMBOL_GPL(taint_transport_clear_io_info_ring_buf);

int taint_transport_init_taint_info_ring_buf(void) {
  int ret = 0;
  if ((ret = kerneltracker_shm_allocate(TAINT_INFO_RING_BUF_SIZE, TAINT_INFO_RING_REGION_ID)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_init_taint_info_ring_buf: fail to allocate taint info ring buf -> %d\n", ret);
    return ret;
  }

  size_t region_size = 0;
  if ((ret = kerneltracker_shm_get_size(TAINT_INFO_RING_REGION_ID, &region_size)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_init_taint_info_ring_buf: fail to get taint info ring buf size -> %d\n", ret);
    return ret;
  }

  KT_TRANSPORT_INFO("taint_transport_init_taint_info_ring_buf: init taint info ring buf success, region size = %zu\n",
                    region_size);
  return ret;
}
EXPORT_SYMBOL_GPL(taint_transport_init_taint_info_ring_buf);

int taint_transport_get_taint_info_integer_raw_json(TaintTable *taint_table, u64 left_operand, u64 right_operand,
                                                    u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid,
                                                    u8 **buffer) {
  if (!buffer) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info_raw_json: buffer is null\n");
    return -EINVAL;
  }

  if (!taint_table) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info_raw_json: taint table is null\n");
    return -EINVAL;
  }

  int ret = 0;
  u8 *left_shadow_json = NULL;
  u8 *right_shadow_json = NULL;
  int left_shadow_allocated = 0;
  int right_shadow_allocated = 0;
  
  if (left_shadow) {
    TaintTableEntry *left_shadow_entry = taint_table_get_entry(taint_table, left_shadow);
    if (!left_shadow_entry) {
      // 如果找不到对应的entry，使用空的JSON对象
      KT_TRANSPORT_INFO("taint_transport_get_taint_info_raw_json: left shadow entry not found, using empty JSON\n");
      left_shadow_json = (u8 *)"{}";
    } else {
      if ((ret = taint_table_entry_serialize(left_shadow_entry, &left_shadow_json)) < 0) {
        KT_TRANSPORT_ERR("taint_transport_get_taint_info_raw_json: fail to serialize left shadow -> %d\n", ret);
        goto out;
      }
      left_shadow_allocated = 1;
    }
  } else {
    left_shadow_json = (u8 *)"{}";
  }

  if (right_shadow) {
    TaintTableEntry *right_shadow_entry = taint_table_get_entry(taint_table, right_shadow);
    if (!right_shadow_entry) {
      // 如果找不到对应的entry，使用空的JSON对象
      KT_TRANSPORT_INFO("taint_transport_get_taint_info_raw_json: right shadow entry not found, using empty JSON\n");
      right_shadow_json = (u8 *)"{}";
    } else {
      if ((ret = taint_table_entry_serialize(right_shadow_entry, &right_shadow_json)) < 0) {
        KT_TRANSPORT_ERR("taint_transport_get_taint_info_raw_json: fail to serialize right shadow -> %d\n", ret);
        goto out;
      }
      right_shadow_allocated = 1;
    }
  } else {
    right_shadow_json = (u8 *)"{}";
  }
  // 构造json字符串
  // 首先计算一下buffer的长度
  int buffer_size = 0;
  buffer_size = strlen(left_shadow_json) + strlen(right_shadow_json) + 1;
  buffer_size += 1024; // 用来存储其他信息

  *buffer = (u8 *)kmalloc(buffer_size, GFP_KERNEL);
  if (!*buffer) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info_raw_json: fail to malloc buffer\n");
    ret = -ENOMEM;
    goto out;
  }
  memset(*buffer, 0, buffer_size);
  // 将json字符串写入到buffer中
  ret = snprintf(*buffer, buffer_size,
                 " \"cmpid\": %llu,\n \t\"left_operand\": %llu,\n \t\"right_operand\": %llu,\n "
                 "\t\"predicate\": %llu,\n \t\"left_shadow\": %s,\n \t\"right_shadow\": %s ",
                 cmpid, left_operand, right_operand, predicate, left_shadow_json, right_shadow_json);
  if (ret >= buffer_size) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info_raw_json: buffer overflow\n");
    ret = -ENOMEM;
    goto out;
  }

out:
  // 为防止内存泄漏，只释放通过kmalloc分配的内存
  if (left_shadow_allocated && left_shadow_json) {
    kfree(left_shadow_json);
  }
  if (right_shadow_allocated && right_shadow_json) {
    kfree(right_shadow_json);
  }
  return ret;
}

int taint_transport_set_taint_info_integer_cmp(TaintTable *taint_table, u64 left_operand, u64 right_operand,
                                               u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid,
                                               char *module_name, char *func_name, u32 row, u32 col, u64 pd) {
  int ret = 0;
  // 先构造json字符串
  u8 *buffer = NULL;
  if ((ret = taint_transport_get_taint_info_integer_raw_json(taint_table, left_operand, right_operand, left_shadow,
                                                             right_shadow, predicate, cmpid, &buffer)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info_integer_cmp: fail to get taint info raw json -> %d\n", ret);
    goto out;
  }
  u32 target_buffer_size = strlen(buffer) + 1024;
  u8 *target_buffer = (u8 *)kmalloc(target_buffer_size, GFP_KERNEL);
  if (!target_buffer) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info_integer_cmp: fail to malloc target buffer\n");
    ret = -ENOMEM;
    goto out;
  }
  memset(target_buffer, 0, target_buffer_size);
  ret = snprintf(target_buffer, target_buffer_size,
                 "{ \"module_name\": \"%s\", \"func_name\": \"%s\", \"row\": %u, \"col\": %u, \"pd\": %llu, %s }", module_name,
                 func_name, row, col, pd, buffer);
  if (ret >= target_buffer_size) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info_integer_cmp: buffer overflow\n");
    ret = -ENOMEM;
    goto out;
  }

  KT_TRANSPORT_INFO("taint_transport_set_taint_info_integer_cmp: target_buffer = %s\n", target_buffer);

  // 构造ring_buf_item
  _kerneltracker_ring_buf_item *item = NULL;
  // 其中json字符串的长度就是ret + 1，因为需要额外存储一个null结尾符
  u32 actual_data_size = ret + 1;  // 使用实际写入的数据大小（包括 null 终止符）
  _kerneltracker_ring_buf_item_init(&item, actual_data_size);

  // 将target_buffer的内容复制到item的数据区域
  u8 *item_data_ptr = (u8 *)((char *)item + sizeof(_kerneltracker_ring_buf_item));
  memcpy(item_data_ptr, target_buffer, actual_data_size);

  // 将其写入到共享内存中
  if ((ret = kerneltracker_write_ring_buf(TAINT_INFO_RING_REGION_ID, item)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info: fail to write taint info ring buf -> %d\n", ret);
    goto out;
  }
out:
  // 为防止内存泄漏，释放item
  if (buffer)
    kfree(buffer);
  if (target_buffer)
    kfree(target_buffer);
  if (item)
    _kerneltracker_ring_buf_item_free(&item);
  return ret;
}
EXPORT_SYMBOL_GPL(taint_transport_set_taint_info_integer_cmp);

int taint_transport_set_taint_info_integer_cmp_fast(TaintTable *taint_table, u64 left_operand, u64 right_operand,
                                                    u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid, u64 pd) {
  int ret = 0;
  // 先构造json字符串
  u8 *buffer = NULL;
  if ((ret = taint_transport_get_taint_info_integer_raw_json(taint_table, left_operand, right_operand, left_shadow,
                                                             right_shadow, predicate, cmpid, &buffer)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info_integer_cmp: fail to get taint info raw json -> %d\n", ret);
    goto out;
  }
  u32 target_buffer_size = strlen(buffer) + 64;  // 增加缓冲区大小以容纳 pd 字段（uint64_t 最大约20字符 + "pd": 等约30字符）
  u8 *target_buffer = (u8 *)kmalloc(target_buffer_size, GFP_KERNEL);
  if (!target_buffer) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info_integer_cmp: fail to malloc target buffer\n");
    ret = -ENOMEM;
    goto out;
  }
  memset(target_buffer, 0, target_buffer_size);
  ret = snprintf(target_buffer, target_buffer_size, "{ \"pd\": %llu, %s }", pd, buffer);
  if (ret >= target_buffer_size) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info_integer_cmp: buffer overflow\n");
    ret = -ENOMEM;
    goto out;
  }

  // 构造ring_buf_item
  _kerneltracker_ring_buf_item *item = NULL;
  // 其中json字符串的长度就是ret + 1，因为需要额外存储一个null结尾符
  _kerneltracker_ring_buf_item_init(&item, target_buffer_size);

  // 将target_buffer的内容复制到item的数据区域
  u8 *item_data_ptr = (u8 *)((char *)item + sizeof(_kerneltracker_ring_buf_item));
  memcpy(item_data_ptr, target_buffer, target_buffer_size);

  // 将其写入到共享内存中
  if ((ret = kerneltracker_write_ring_buf(TAINT_INFO_RING_REGION_ID, item)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_set_taint_info: fail to write taint info ring buf -> %d\n", ret);
    goto out;
  }
out:
  // 为防止内存泄漏，释放item
  if (buffer)
    kfree(buffer);
  if (target_buffer)
    kfree(target_buffer);
  if (item)
    _kerneltracker_ring_buf_item_free(&item);
  return ret;
}
EXPORT_SYMBOL_GPL(taint_transport_set_taint_info_integer_cmp_fast);

int taint_transport_set_taint_info_float_cmp(TaintTable *taint_table, double left_operand, double right_operand,
                                             u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid,
                                             char *module_name, char *func_name, u32 row, u32 col, u64 pd) {
  return 0;
}
EXPORT_SYMBOL_GPL(taint_transport_set_taint_info_float_cmp);

int taint_transport_set_taint_info_float_cmp_fast(TaintTable *taint_table, double left_operand, double right_operand,
                                                  u64 left_shadow, u64 right_shadow, u32 predicate, u32 cmpid, u64 pd) {
  return 0;
}
EXPORT_SYMBOL_GPL(taint_transport_set_taint_info_float_cmp_fast);

#else
// 用户态空间API
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define SHARED_MEM_PATH_PREFIX "/dev/shm/rfuzzer_taint_ivshmem_"
#define SHARED_MEM_PATH_SUFFIX ".bin"
static off_t file_size = 0;
static int ring_buf_fd = -1;

int taint_transport_init_ring_buf(int region_id, int fd) {
  if (region_id < 0 || region_id >= MAX_SHARED_MEMORY_REGIONS) {
    KT_TRANSPORT_ERR("taint_transport_init_ring_buf: region_id is out of range\n");
    return -EINVAL;
  }
  // 如果该ring已经被初始化了，那就直接返回0，跳过初始化
  if (KT_RINGS[region_id]) {
    return 0;
  }

  if (fd < 0) {
    KT_TRANSPORT_ERR("taint_transport_init_ring_buf: fd is invalid\n");
    return -fd;
  }

  // 获取文件大小
  file_size = lseek(fd, 0, SEEK_END);
  if (file_size == -1) {
    KT_TRANSPORT_ERR("获取文件大小失败，错误代码: %d\n", errno);
    close(fd);
    return -errno;
  }

  KT_TRANSPORT_INFO("文件大小: %ld 字节\n", file_size);

  // 映射文件到内存（需要写权限以进行同步原语与指针更新）
  void *mapped_memory = mmap(NULL, file_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (mapped_memory == MAP_FAILED) {
    KT_TRANSPORT_ERR("内存映射失败，错误代码: %d\n", errno);
    close(fd);
    return -1;
  }

  // 获取region - 使用与内核驱动兼容的结构体
  KT_TRANSPORT_INFO("准备访问region_header...\n");
  struct concise_shared_memory_region_header *region_header =
      (struct concise_shared_memory_region_header *)mapped_memory;
  KT_TRANSPORT_INFO("region_header地址: %#x\n", (void *)region_header);

  KT_TRANSPORT_INFO("准备读取magic字段...\n");
  uint32_t magic_value = region_header->magic;
  KT_TRANSPORT_INFO("region_header->magic: 0x%x\n", magic_value);
  KT_TRANSPORT_INFO("期望的magic: 0x%x\n", CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC);

  // 检查magic字段
  if (magic_value != CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC) {
    KT_TRANSPORT_ERR("错误的magic字段: 0x%x，期望: 0x%x\n", magic_value, CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC);
    return -1;
  }
  KT_TRANSPORT_INFO("验证magic字段成功: 0x%x\n", region_header->magic);

  // 直接访问region信息，不使用锁（因为内核驱动可能没有正确初始化锁）
  struct concise_shared_memory_region_info region_info = region_header->regions[region_id];
  int retry = 100;
  while (retry--) {
    if (region_info.is_allocated) {
      KT_TRANSPORT_INFO("区域已分配\n");
      break;
    }
    KT_TRANSPORT_INFO("区域未分配，等待100ms...\n");
    struct timespec ts = {0, 100000000}; // 100ms in nanoseconds
    nanosleep(&ts, NULL);
  }
  if (retry <= 0) {
    KT_TRANSPORT_ERR("已超时...退出程序\n");
    return -1;
  }

  KT_TRANSPORT_INFO("获取region成功!地址: %#x\n", (char *)mapped_memory + region_info.offset);
  KT_TRANSPORT_INFO("region_info.offset: %u\n", region_info.offset);
  KT_TRANSPORT_INFO("region_info.size: %zu\n", region_info.size);

  _kerneltracker_ring_buf *ring = (_kerneltracker_ring_buf *)((char *)mapped_memory + region_info.offset);
  KT_TRANSPORT_INFO("ring buffer地址: %#x\n", (void *)ring);

  // 检查ring buffer是否有效
  if (!ring) {
    KT_TRANSPORT_ERR("ring buffer指针为空\n");
    return -1;
  }

  KT_RINGS[region_id] = ring;
  KT_TRANSPORT_INFO("taint_transport_init_ring_buf: init ring buf success, ring = %#x\n", ring);
  return 0;
}

int taint_transport_init_ring_buf_from_env(int region_id) {
  // 如果此前还没有打开共享文件，则尝试打开，
  // 并把文件描述符（fd）保存到ring_buf_fd中
  if (ring_buf_fd == -1) {
    // 打开共享内存文件（需要读写，以便更新共享区中的锁与指针）

    int vm_index = -1;
    // 从环境变量RFUZZER_VM_INDEX中获取vm的idx并转换为int
    const char *vm_index_env = getenv("RFUZZER_VM_INDEX");
    if (!vm_index_env || vm_index_env[0] == '\0') {
      KT_TRANSPORT_ERR("未设置环境变量RFUZZER_VM_INDEX\n");
      return -EINVAL;
    }

    errno = 0;
    char *endptr = NULL;
    long parsed = strtol(vm_index_env, &endptr, 10);
    if (errno != 0 || endptr == vm_index_env || *endptr != '\0' || parsed < 0 || parsed > INT_MAX) {
      KT_TRANSPORT_ERR("环境变量RFUZZER_VM_INDEX格式非法: %s\n", vm_index_env);
      return -EINVAL;
    }
    vm_index = (int)parsed;

    char shared_mem_path[1024];
    snprintf(shared_mem_path, sizeof(shared_mem_path), "%s%d%s", SHARED_MEM_PATH_PREFIX, vm_index, SHARED_MEM_PATH_SUFFIX);

    int fd = open(shared_mem_path, O_RDWR);
    if (fd == -1) {
      KT_TRANSPORT_ERR("打开共享内存文件失败，错误代码: %d\n", errno);
      return -errno;
    }
    ring_buf_fd = fd;
  }

  return taint_transport_init_ring_buf(region_id, ring_buf_fd);
}

int taint_transport_init_ring_buf_from_path(char* shm_path, int region_id) {
  // 如果此前已经打开了共享文件，那就不需要重复打开并初始化了
  if(ring_buf_fd == -1){
    int fd = open(shm_path, O_RDWR);
    if(fd == -1){
      KT_TRANSPORT_ERR("打开共享内存文件失败，错误代码: %d\n", errno);
      return -errno;
    }
    ring_buf_fd = fd;
  }

  return taint_transport_init_ring_buf(region_id, ring_buf_fd);
}

int taint_transport_init_io_info_ring_buf_from_path(char* shm_path) { return taint_transport_init_ring_buf_from_path(shm_path, IO_INFO_RING_REGION_ID); }

int taint_transport_init_io_info_ring_buf_from_env(void) { return taint_transport_init_ring_buf_from_env(IO_INFO_RING_REGION_ID); }

int taint_transport_set_io_info(u64 bar_id, u64 io_addr, u64 times) {
  int ret = 0;
  KT_TRANSPORT_INFO("taint_transport_set_io_info: bar_id = %llu, io_addr = %#x, times = %llu\n", bar_id,
                    (void *)io_addr, times);
  _kerneltracker_ring_buf *io_ring = KT_RINGS[IO_INFO_RING_REGION_ID];
  if (!io_ring) {
    KT_TRANSPORT_ERR("taint_transport_set_io_info: io ring is null\n");
    return -1;
  }

  _kerneltracker_ring_buf_item *item = NULL;
  _kerneltracker_ring_buf_item_init(&item, IO_INFO_MSG_SIZE);
  if (!item) {
    KT_TRANSPORT_ERR("taint_transport_set_io_info: fail to init io info ring buf item\n");
    return -1;
  }
  u64 *data_ptr = (u64 *)((char *)item + sizeof(_kerneltracker_ring_buf_item));
  data_ptr[0] = bar_id;
  data_ptr[1] = io_addr;
  data_ptr[2] = times;

  if ((ret = _kerneltracker_ring_buf_push(io_ring, item)) < 0) {
    KT_TRANSPORT_ERR("taint_transport_set_io_info: fail to push io info ring buf\n");
    return ret;
  }
  _kerneltracker_ring_buf_item_free(&item);
  return 0;
}

int taint_transport_clear_io_info_ring_buf(void) {
  _kerneltracker_ring_buf *io_ring = KT_RINGS[IO_INFO_RING_REGION_ID];
  if (!io_ring) {
    // 如果 ring buffer 还没有初始化，先尝试初始化它
    KT_TRANSPORT_INFO("taint_transport_clear_io_info_ring_buf: io ring is null, attempting to initialize...\n");
    int init_ret = taint_transport_init_io_info_ring_buf_from_env();
    if (init_ret < 0) {
      // 如果初始化失败，返回成功（因为如果 ring buffer 不存在，就没有需要清空的内容）
      KT_TRANSPORT_INFO("taint_transport_clear_io_info_ring_buf: io ring not initialized, nothing to clear\n");
      return 0;
    }
    // 重新获取 ring buffer
    io_ring = KT_RINGS[IO_INFO_RING_REGION_ID];
    if (!io_ring) {
      KT_TRANSPORT_INFO("taint_transport_clear_io_info_ring_buf: io ring still null after initialization, nothing to clear\n");
      return 0;
    }
  }
  
  int ret = _kerneltracker_ring_buf_clear(io_ring);
  if (ret == 0) {
    KT_TRANSPORT_INFO("taint_transport_clear_io_info_ring_buf: cleared io info ring buf successfully\n");
  } else {
    KT_TRANSPORT_ERR("taint_transport_clear_io_info_ring_buf: failed to clear io info ring buf -> %d\n", ret);
  }
  return ret;
}

int taint_transport_init_taint_info_ring_buf_from_path(char* shm_path) { return taint_transport_init_ring_buf_from_path(shm_path, TAINT_INFO_RING_REGION_ID); }

int taint_transport_init_taint_info_ring_buf_from_env(void) { return taint_transport_init_ring_buf_from_env(TAINT_INFO_RING_REGION_ID); }

int taint_transport_get_taint_info(u8 **buf) {
  int ret = 0;
  if (!buf) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info: buf is null\n");
    ret = -EINVAL;
    goto out;
  }

  _kerneltracker_ring_buf *taint_ring = KT_RINGS[TAINT_INFO_RING_REGION_ID];
  if (!taint_ring) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info: taint ring is null\n");
    ret = -1;
    goto out;
  }

  _kerneltracker_ring_buf_item *item = NULL;
  
  // 添加重试逻辑，处理 EAGAIN（当检测到损坏的数据并尝试跳过时）
  int retry_count = 3;
  while (retry_count > 0) {
    ret = _kerneltracker_ring_buf_pop(taint_ring, &item);
    if (ret >= 0) {
      break; // 成功
    }
    if (ret == -EAGAIN) {
      // 检测到损坏的数据，已尝试跳过，重试
      retry_count--;
      if (retry_count > 0) {
        KT_TRANSPORT_ERR("taint_transport_get_taint_info: corrupted item detected, retrying... (%d retries left)\n", retry_count);
        continue;
      } else {
        KT_TRANSPORT_ERR("taint_transport_get_taint_info: failed after retries, ring buffer may be corrupted\n");
        goto out;
      }
    } else {
      // 其他错误，直接返回
      KT_TRANSPORT_ERR("taint_transport_get_taint_info: fail to pop taint info ring buf (ret=%d)\n", ret);
      goto out;
    }
  }
  
  if (ret < 0) {
    goto out;
  }
  
  // 验证 item 指针的有效性，防止 SIGBUS
  if (!item) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info: item is null after pop\n");
    ret = -EINVAL;
    goto out;
  }
  
  // 安全地读取 item->length，防止 SIGBUS
  // 先将 item header 复制到局部变量，避免直接访问可能无效的内存
  _kerneltracker_ring_buf_item item_header;
  memcpy(&item_header, item, sizeof(_kerneltracker_ring_buf_item));
  
  // 验证 item->length 的有效性，防止访问无效内存
  // 设置一个合理的最大值（例如 10MB），避免异常大的值导致内存分配失败
  const size_t MAX_TAINT_INFO_SIZE = 10 * 1024 * 1024; // 10MB
  size_t item_length_value = item_header.length;
  if (item_length_value == 0 || item_length_value > MAX_TAINT_INFO_SIZE) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info: invalid item length %zu\n", item_length_value);
    ret = -EINVAL;
    goto out;
  }
  
  // 将item中的数据值拷贝到buffer中
  *buf = (u8 *)malloc(item_length_value + 10);
  if (!*buf) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info: fail to malloc buffer\n");
    ret = -ENOMEM;
    goto out;
  }

  u8 *data_ptr = (u8 *)((char *)item + sizeof(_kerneltracker_ring_buf_item));
  if (!data_ptr) {
    KT_TRANSPORT_ERR("taint_transport_get_taint_info: data_ptr is null\n");
    ret = -EINVAL;
    goto out;
  }
  
  // 使用安全的内存拷贝，避免访问无效内存
  memcpy(*buf, data_ptr, item_length_value);
  // ret 的就是buffer的长度
  ret = item_length_value;
out:
  // 为了防止内存泄漏，释放item
  if (item)
    _kerneltracker_ring_buf_item_free(&item);
  return ret;
}

#endif