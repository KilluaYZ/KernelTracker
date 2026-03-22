/*
 * 测试GuestOS内核态与HostOS用户态的跨OS通信
 * 这个模块在GuestOS中运行，向共享内存写入数据
 */

#include "ring_buf/ring_buf.h"
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/jiffies.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/timer.h>

/* 声明外部函数 */
extern int kerneltracker_shm_read(int region_id, void *buffer, size_t offset, size_t count);
extern int kerneltracker_shm_write(int region_id, const void *buffer, size_t offset, size_t count);
extern int kerneltracker_shm_allocate(size_t size, int region_id);
extern int kerneltracker_shm_get_phys_addr(int region_id, phys_addr_t *phys_addr);
extern int kerneltracker_shm_get_size(int region_id, size_t *size);
extern int kerneltracker_read_ring_buf(int region_id, _kerneltracker_ring_buf_item **item);
extern int kerneltracker_write_ring_buf(int region_id, _kerneltracker_ring_buf_item *item);

static int test_region_id = 0;
static struct timer_list test_timer;
static int message_counter = 0;

/* 定时器回调函数，定期向共享内存写入数据 */
static void test_timer_callback(struct timer_list *t) {
  char message[256];
  int ret;
  unsigned long jiffies_now = jiffies;

  if (test_region_id < 0) {
    pr_err("共享内存区域未分配\n");
    return;
  }

  /* 构造消息 */
  snprintf(message, sizeof(message), "GuestOS Message #%d at jiffies=%lu", message_counter++, jiffies_now);

  /* 写入共享内存 */
  // ret = kerneltracker_shm_write(test_region_id, message, 0, strlen(message) + 1);
  // 写入环形缓冲区
  _kerneltracker_ring_buf_item *item = NULL;
  ret = _kerneltracker_ring_buf_item_init(&item, strlen(message) + 1);
  if (ret < 0) {
    pr_err("初始化环形缓冲区失败: %d\n", ret);
    goto out;
  }
  memcpy((char *)item + sizeof(_kerneltracker_ring_buf_item), message, strlen(message) + 1);
  ret = kerneltracker_write_ring_buf(test_region_id, item);
  if (ret < 0) {
    pr_err("写入环形缓冲区失败: %d\n", ret);
    goto out;
  }
  pr_err("写入环形缓冲区成功: %s\n", message);
  _kerneltracker_ring_buf_item_free(&item);

out:
  pr_err("设定下一次定时器\n");
  /* 设置下次定时器（每5秒） */
  mod_timer(&test_timer, jiffies + msecs_to_jiffies(5000));
}

static int __init test_init(void) {
  phys_addr_t phys_addr;
  size_t region_size;
  int ret;

  pr_err("开始跨OS通信测试\n");

  /* 分配共享内存区域 */
  ret = kerneltracker_shm_allocate(4 * 1024, test_region_id);
  if (ret < 0) {
    pr_err("无法分配共享内存区域: %d\n", ret);
    return ret;
  }

  pr_err("成功分配共享内存区域，ID: %d\n", test_region_id);

  /* 获取物理地址 */
  ret = kerneltracker_shm_get_phys_addr(test_region_id, &phys_addr);
  if (ret < 0) {
    pr_err("无法获取物理地址: %d\n", ret);
    return ret;
  }

  pr_err("共享内存物理地址: 0x%llx\n", (unsigned long long)phys_addr);

  /* 获取区域大小 */
  ret = kerneltracker_shm_get_size(test_region_id, &region_size);
  if (ret < 0) {
    pr_err("无法获取区域大小: %d\n", ret);
    return ret;
  }

  pr_err("共享内存区域大小: %zu 字节\n", region_size);

  /* 设置定时器，定期写入数据 */
  timer_setup(&test_timer, test_timer_callback, 0);
  mod_timer(&test_timer, jiffies + msecs_to_jiffies(1000)); /* 1秒后开始 */

  pr_err("跨OS通信测试已启动，GuestOS将每5秒向共享内存写入数据\n");
  pr_err("HostOS用户态程序应该能够读取到这些数据\n");

  return 0;
}

static void __exit test_exit(void) {
  pr_err("停止跨OS通信测试\n");

  /* 删除定时器 */
  timer_delete_sync(&test_timer);

  if (test_region_id >= 0) {
    pr_err("注意：共享内存区域 %d 仍然存在，直到KernelTracker驱动卸载\n", test_region_id);
  }
}

module_init(test_init);
module_exit(test_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("ZiYang <2959243019@qq.com>");
MODULE_DESCRIPTION("跨OS通信测试模块");
MODULE_VERSION("1.0");
