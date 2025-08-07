#include <klib.h>
#include <klib-macros.h>
#define STACK_SIZE 8192
#define MAX_CPU 16
#define MAX_TASKS 64
enum tr_status
{
	RUNABLE=1,
  BLOCKED,
  RUNNING,
};
typedef struct task
{
  int index;//该task在数组alltasks中的下标
  enum tr_status status;//该task的运行状态
  char name[20];
  Context context;//中断不允许嵌套
  uint8_t stack[STACK_SIZE];//内核栈
}task_t;

extern task_t* volatile currents[MAX_CPU];
extern task_t* alltasks[MAX_TASKS];
extern size_t task_cnt;
#define _current currents[cpu_current()]//当前cpu的current线程
