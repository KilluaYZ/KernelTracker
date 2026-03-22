#include <errno.h>
#include <fcntl.h>
#include <ring_buf/ring_buf.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <stdatomic.h>

#define SHARED_MEM_PATH "/dev/shm/ivshmem.bin"
#define MAX_MESSAGE_LENGTH 256

static volatile int running = 1;
const int REGION_0 = 0;
const int REGION_1 = 1;

/* 信号处理函数 */
void signal_handler(int sig) {
  printf("\n收到信号 %d，正在退出...\n", sig);
  running = 0;
}

int main(void) {
  int fd;
  void *mapped_memory;
  char *message_buffer;
  long file_size;
  // 移除未使用的变量

  /* 设置信号处理 */
  signal(SIGINT, signal_handler);
  signal(SIGTERM, signal_handler);

  printf("HostOS用户态程序启动，正在监控GuestOS内核态数据...\n");
  printf("共享内存文件: %s\n", SHARED_MEM_PATH);

  // 打开共享内存文件（需要读写，以便更新共享区中的锁与指针）
  fd = open(SHARED_MEM_PATH, O_RDWR);
  if (fd == -1) {
    printf("打开共享内存文件失败，错误代码: %d\n", errno);
    return -1;
  }

  printf("成功打开共享内存文件，文件描述符: %d\n", fd);

  // 获取文件大小
  file_size = lseek(fd, 0, SEEK_END);
  if (file_size == -1) {
    printf("获取文件大小失败，错误代码: %d\n", errno);
    close(fd);
    return -1;
  }

  printf("文件大小: %ld 字节\n", file_size);

  // 映射文件到内存（需要写权限以进行同步原语与指针更新）
  mapped_memory = mmap(NULL, file_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (mapped_memory == MAP_FAILED) {
    printf("内存映射失败，错误代码: %d\n", errno);
    close(fd);
    return -1;
  }

  printf("成功映射文件到内存，地址: %#x\n", mapped_memory);
  printf("开始监控GuestOS数据...\n");
  printf("按Ctrl+C退出程序\n\n");

  // 分配消息缓冲区
  message_buffer = malloc(MAX_MESSAGE_LENGTH);
  if (!message_buffer) {
    printf("分配内存失败\n");
    munmap(mapped_memory, file_size);
    close(fd);
    return -1;
  }

  printf("分配message_buffer成功!地址: %#x\n", message_buffer);

  // 获取region - 使用与内核驱动兼容的结构体
  printf("准备访问region_header...\n");
  struct concise_shared_memory_region_header *region_header = (struct concise_shared_memory_region_header *)mapped_memory;
  printf("region_header地址: %#x\n", (void*)region_header);
  
  printf("准备读取magic字段...\n");
  uint32_t magic_value = region_header->magic;
  printf("region_header->magic: 0x%x\n", magic_value);
  printf("期望的magic: 0x%x\n", CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC);
  
  // 检查magic字段
  if (magic_value != CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC) {
    printf("错误的magic字段: 0x%x，期望: 0x%x\n", magic_value, CONCISE_SHARED_MEMORY_REGION_HEADER_MAGIC);
    goto out;
  }
  printf("验证magic字段成功: 0x%x\n", region_header->magic);
  
  // 直接访问region信息，不使用锁（因为内核驱动可能没有正确初始化锁）
  struct concise_shared_memory_region_info region_info = region_header->regions[REGION_0];
  int retry = 100;
  while (retry--) {
    if (region_info.is_allocated) {
      printf("区域已分配\n");
      break;
    }
    printf("区域未分配，等待100ms...\n");
    usleep(100000); // 100ms
  }
  if(retry <= 0){
    printf("已超时...退出程序\n");
    goto out;
  }

  printf("获取region成功!地址: %#x\n", (char*)mapped_memory + region_info.offset);
  printf("region_info.offset: %u\n", region_info.offset);
  printf("region_info.size: %zu\n", region_info.size);

  _kerneltracker_ring_buf *ring = (_kerneltracker_ring_buf *)((char*)mapped_memory + region_info.offset);
  printf("ring buffer地址: %#x\n", (void*)ring);
  
  // 检查ring buffer是否有效
  if (!ring) {
    printf("ring buffer指针为空\n");
    goto out;
  }
  
  // 检查ring buffer的futex_lock字段是否可访问
  printf("准备检查ring buffer的futex_lock字段...\n");
  printf("ring->futex_lock地址: %#x\n", (void*)&ring->futex_lock);
  printf("ring->futex_lock值: %d\n", ring->futex_lock);
  
  // 检查ring buffer是否已正确初始化
  printf("检查ring buffer初始化状态...\n");
  printf("ring->length: %zu\n", ring->length);
  printf("ring->item_cnt: %zu\n", ring->item_cnt);
  printf("ring->free_length: %zu\n", ring->free_length);
  
  printf("开始监控GuestOS数据...\n");
  // 主监控循环
  while (running) {
    _kerneltracker_ring_buf_item *item = NULL;
    int pop_ret = _kerneltracker_ring_buf_pop(ring, &item);
    if (pop_ret == 0) {
      memcpy(message_buffer, (char *)item + sizeof(_kerneltracker_ring_buf_item), item->length);
      message_buffer[item->length] = '\0'; // 确保字符串结束
      printf("HostOS读取到GuestOS数据: %s\n", message_buffer);
      _kerneltracker_ring_buf_item_free(&item);
    } else if (pop_ret == -ENODATA) {
      // 环为空，稍候重试
      usleep(10000); // 10ms
    } else {
      // 其它错误，打印并稍候重试，避免使用未初始化的 item
      printf("ring_buf_pop 失败，ret=%d\n", pop_ret);
      usleep(10000); // 10ms
    }
    // 短暂休眠，避免忙等
    usleep(90000); // 补足到约100ms节奏
  }

out:
  printf("\n程序退出，清理资源...\n");

  // 清理资源
  free(message_buffer);
  if (munmap(mapped_memory, file_size) == -1) {
    printf("取消内存映射失败，错误代码: %d\n", errno);
  }

  if (close(fd) == -1) {
    printf("关闭文件失败，错误代码: %d\n", errno);
  }

  printf("程序执行完成\n");
  return 0;
}
