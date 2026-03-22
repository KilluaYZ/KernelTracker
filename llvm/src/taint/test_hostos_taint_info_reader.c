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
#include "taint/transport.h"

#define SHARED_MEM_PATH "/dev/shm/rfuzzer_taint_ivshmem_0.bin"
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
  /* 设置信号处理 */
  signal(SIGINT, signal_handler);
  signal(SIGTERM, signal_handler);
  int ret = 0;
  // 初始化ring
  ret = taint_transport_init_taint_info_ring_buf_from_path(SHARED_MEM_PATH);
  if (ret < 0) {
    printf("taint_transport_init_taint_info_ring_buf failed with code : %d\n", ret);
    return -1;
  }
  
  printf("开始监控GuestOS数据...\n");
  // 主监控循环
  while (running) {
    u8 *buf = NULL;
    ret = taint_transport_get_taint_info(&buf);
    if (ret < 0) {
      printf("taint_transport_get_taint_info failed with code : %d\n", ret);
    }
    printf("taint_transport_get_taint_info: %s\n", buf);
    free(buf);
    // 短暂休眠，避免忙等
    usleep(90000); // 补足到约100ms节奏
  }
  printf("\n程序退出，清理资源...\n");
  printf("程序执行完成\n");
  return 0;
}
