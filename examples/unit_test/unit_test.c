#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int test_cmp(int a, int b) {
  if (a > b) {
    return 1;
  }
  return 0;
}

int test_cmp_float(float a, float b) {
  if (a > b) {
    return 1;
  }
  return 0;
}

int test_switch(int a) {
  int ret = 0;
  int b = 10;
  int c = a + b - 2;
  switch (c) {
  case 1:
    ret += 1;
  case 2:
    ret += 2;
  case 3:
    ret += 3;
  case 4:
    ret += 4;
  case 5:
    ret += 5;
  case 6:
    ret += 6;
  default:
    ret += 0;
  }
  return ret;
}

int test_arithmetic_integer(int a, int b) {
  int ret = 0;
  int sum = a + b;
  if (sum > 10) {
    ret += sum + 10;
  };
  int diff = a - b;
  if (diff > 10) {
    ret += diff + 10;
  };
  int product = a * b;
  if (product > 10) {
    ret += product + 10;
  };
  int quotient = a / b;
  if (quotient > 10) {
    ret += quotient + 10;
  };
  int remainder = a % b;
  if (remainder > 10) {
    ret += remainder + 10;
  };
  printf("sum: %d, diff: %d, product: %d, quotient: %d, remainder: %d\n", sum,
         diff, product, quotient, remainder);
  return ret;
}

int test_arithmetic_float(float a, float b) {
  int ret = 0;
  float sum = a + b;
  if (sum > 10) {
    ret += sum + 10;
  };
  float diff = a - b;
  if (diff > 10) {
    ret += diff + 10;
  };
  float product = a * b;
  if (product > 10) {
    ret += product + 10;
  };
  float quotient = a / b;
  if (quotient > 10) {
    ret += quotient + 10;
  };
  printf("sum: %f, diff: %f, product: %f, quotient: %f, remainder: %f\n", sum,
         diff, product, quotient);
  return ret;
}

// ============================

struct test_struct {
  int a;
  int b;
};

int test_struct_helper(struct test_struct a, struct test_struct b) {
  int ret = 0;
  int sum = a.a + b.a;
  if (sum > 10) {
    ret += sum + 10;
  };
  int diff = a.a - b.a;
  if (diff > 11) {
    ret += diff + 10;
  };
  int product = a.a * b.a;
  if (product > 12) {
    ret += product + 10;
  };
  int quotient = a.a / b.a;
  if (quotient > 13) {
    ret += quotient + 10;
  };
  printf("sum: %d, diff: %d, product: %d, quotient: %d\n", sum, diff, product,
         quotient);
  return ret;
}

int test_struct() {
  struct test_struct a;
  struct test_struct b;
  a.a = 1;
  b.a = 2;
  int ret = test_struct_helper(a, b);
  printf("ret: %d\n", ret);
  return 0;
}

// ============================

int test_array_helper(int *a, int *b) {
  int ret = 0;
  int sum = a[0] + b[1];
  if (sum > 10) {
    ret += sum + 10;
  };
  int diff = a[2] - b[3];
  if (diff > 11) {
    ret += diff + 10;
  };
  int product = a[4] * b[5];
  if (product > 12) {
    ret += product + 10;
  };
  int quotient = a[6] / b[7];
  if (quotient > 13) {
    ret += quotient + 10;
  };
  printf("sum: %d, diff: %d, product: %d, quotient: %d\n", sum, diff, product,
         quotient);
  return ret;
}

void test_array() {
  int a[10];
  int b[10];
  for (int i = 0; i < 10; i++) {
    a[i] = i;
    b[i] = i + 10;
    if (i > 0) {
      b[i - 1] = a[i] + 1;
    }
  }
  int ret = test_array_helper(a, b);
  printf("ret: %d\n", ret);
}

// ============================
int test_pointer_helper(int *a, int *b, int *d) {
  int ret = 0;
  int sum = *a + *b + *d;
  if (sum > 10) {
    ret += sum + 10;
  };
  int diff = *a - *b;
  if (diff > 11) {
    ret += diff + 10;
  };
  int product = *a * *b;
  if (product > 12) {
    ret += product + 10;
  };
  int quotient = *a / *b;
  if (quotient > 13) {
    ret += quotient + 10;
  };
  printf("sum: %d, diff: %d, product: %d, quotient: %d\n", sum, diff, product,
         quotient);
  return ret;
}

void test_pointer() {
  int *a = (int *)malloc(sizeof(int));
  int *b = (int *)malloc(sizeof(int));
  int c = 11;
  int *d = &c;
  *a = 1;
  *b = 2;
  int ret = test_pointer_helper(a, b, d);
  printf("ret: %d\n", ret);
}

// ============================

char *test_string_helper(char *a, char *b) {
  char *c = strcat(a, b);
  return c;
}

void test_string() {
  char *a = "hello";
  char *b = (char *)malloc(sizeof(char) * 6);
  char *c = test_string_helper(a, b);
  printf("c: %s\n", c);
}

// ============================
struct test_struct_a {
  int x;
  int y;
};

struct test_struct_b {
  int x;
  struct test_struct_a a;
  struct test_struct_a *ptr;
};

struct test_struct_c {
  int x;
  struct test_struct_b b;
  struct test_struct_b *ptr;
};

int test_nested_struct_helper(struct test_struct_c *c) {
  int ret = 0;
  int sum = c->x + c->b.x;
  if (sum > 10) {
    ret += sum + 10;
  };
  int diff = c->x - c->b.a.x;
  if (diff > 11) {
    ret += diff + 10;
  };
  int product = c->x * c->b.a.y;
  if (product > 12) {
    ret += product + 10;
  };
  int quotient = c->b.ptr->y / c->b.a.y;
  if (quotient > 13) {
    ret += quotient + 10;
  };
  printf("sum: %d, diff: %d, product: %d, quotient: %d\n", sum, diff, product,
         quotient);
  return ret;
}

void test_nested_struct() {

  struct test_struct_c *c =
      (struct test_struct_c *)malloc(sizeof(struct test_struct_c));
  struct test_struct_b *b =
      (struct test_struct_b *)malloc(sizeof(struct test_struct_b));
  struct test_struct_a *a1 =
      (struct test_struct_a *)malloc(sizeof(struct test_struct_a));
  struct test_struct_a *a2 =
      (struct test_struct_a *)malloc(sizeof(struct test_struct_a));

  a1->x = 1;
  a1->y = 2;
  a2->x = 3;
  a2->y = 4;
  b->x = 5;
  b->a = *a1;
  b->ptr = a2;
  c->x = 6;
  c->b = *b;
  c->ptr = b;

  int ret = test_nested_struct_helper(c);
  printf("ret: %d\n", ret);
}

// ============================

// has indirect shadow
int test_ret_shadow_helper3(int a, int b) {
  int x = 0;
  if (a == b) {
    x = 1;
  } else {
    x = 2;
  }
  return x;
}

// has direct shadow
int test_ret_shadow_helper2(int a, int b) {
  int x = 0;
  int y = 100;
  if (a > b) {
    x = a + y;
  } else {
    x = b - y;
  }
  return x;
}

// no shadow
int test_ret_shadow_helper1(int a, int b) {
  int x = 0;
  int y = 0;
  if (a > b) {
    x = 1;
    y = 2;
  } else {
    x = 2;
    y = 1;
  }
  return 0;
}

// ============================
void test_ret_shadow(int a, int b) {
  int ret1 = test_ret_shadow_helper1(a, b);
  int ret2 = test_ret_shadow_helper2(a, b);
  int ret3 = test_ret_shadow_helper3(a, b);
  if (ret2 == 1) {
    printf("ret2 is 1\n");
  } else {
    printf("ret2 is not 1\n");
  }

  printf("ret1: %d, ret2: %d, ret3: %d\n", ret1, ret2, ret3);
}

// ============================
// Indirect Call Test

// simple indirect call
int simple_indirect_call() {
  int ret = 0;
  int (*func)(int, int) = test_arithmetic_integer;
  ret += test_arithmetic_integer(3, 4) + 10;
  ret += func(1, 2) + 10;
  printf("ret: %d\n", ret);
  return ret;
}

// complex indirect call
int simple_sum(int a, int b) { return a + b; }

int complex_indirect_call_helper(int (*func)(int, int), int a, int b) {
  int c = 10;
  int d = a + b + c;
  int (*add_func)(int, int) = simple_sum;
  int e = add_func(a, b);
  return func(d, e);
}

int complex_indirect_call() {
  int ret = 0;
  int (*func)(int, int) = test_arithmetic_integer;
  ret += test_arithmetic_integer(3, 4) + 10;
  ret += complex_indirect_call_helper(func, 1, 2) + 10;
  printf("ret: %d\n", ret);
  return ret;
}

// ================ 隐式信息流 ================
// 这个函数演示了隐式数据流的问题
int test_implicit_dataflow(int a, int b) {
  int x = 0;

  // 这个条件分支会影响x的值，即使x本身是常量
  if (a == b) {
    x = 1;
  } else if (a > b) {
    x = test_arithmetic_integer(1, 2);
  } else {
    x = 2;
  }

  // 从直接污点追踪的角度，x是常量，但实际上x的选择依赖于a和b
  // 因此x应该继承a和b的污点标签
  return x;
}

// 另一个例子：使用switch语句
int test_switch_implicit_dataflow(int value) {
  int result = 0;

  switch (value) {
  case 1:
    result = 10;
    break;
  case 2:
    result = test_arithmetic_integer(1, 2);
    break;
  case 3:
    result = 30;
    break;
  default:
    result = 0;
    break;
  }

  // result的值依赖于value，应该继承value的污点标签
  return result;
}

// 使用三元运算符的例子
int test_ternary_implicit_dataflow(int a, int b) {
  // 三元运算符本质上是一个select指令
  int result = (a > b) ? 100 : 200;

  // result的选择依赖于a和b的比较，应该继承a和b的污点标签
  return result;
}

// static function
static int safe_add(int a, int b, int *c) {
  if (a > INT32_MAX - b) {
    return -1;
  }
  *c = a + b;
  return 0;
}

int main() {
  test_cmp(25, 5);
  test_cmp_float(25.5, 5.5);

  test_switch(5);

  test_arithmetic_integer(34, 5);
  test_arithmetic_float(34.5, 5.5);

  test_struct();
  test_array();
  test_pointer();
  test_string();
  test_nested_struct();

  test_ret_shadow(1, 2);

  simple_indirect_call();
  complex_indirect_call();

  test_implicit_dataflow(1, 2);
  test_switch_implicit_dataflow(2);
  test_ternary_implicit_dataflow(1, 2);

  int a = 999, b = 1000, c = 0;
  int ret = safe_add(a, b, &c);
  printf("safe add %d + %d = %d with retcode %d\n", a, b, c, ret);

  return 0;
}