#ifndef THROFFS_H
#define THROFFS_H

/*
 * struct thread / thread_machine 偏移。全部待首轮装机校准。
 * 校准方法：RTC 日志里 TH1..TH3 三个自检点必须全绿，
 * 任一红点就按日志给的实测值改这一张表。
 */

#define THREAD_OFF_TASK         0x10    /* thread->task */
#define THREAD_OFF_MACHINE      0x48    /* thread->machine 起点 */
#define THREAD_OFF_AST          0x40

/* thread_machine 内寄存器 */
#define MACHINE_OFF_X0          0x00
#define MACHINE_OFF_X1          0x08
#define MACHINE_OFF_LR          0x80
#define MACHINE_OFF_SP          0x88
#define MACHINE_OFF_PC          0x90
#define MACHINE_OFF_CPSR        0x98
#define MACHINE_SIZE            0xD0

#define THREAD_OFF_LIST         0x00    /* thread->links */

#endif /* THROFFS_H */