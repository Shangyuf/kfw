#ifndef PROCESS_H
#define PROCESS_H

#include <stdint.h>
#include <stdbool.h>

uint64_t proc_by_comm(const char *comm);
uint64_t proc_by_pid(int pid);
uint64_t proc_task_addr(uint64_t proc);
int      proc_pid_of(uint64_t proc);

/* 目标游戏（可执行名由 game_set_name 指定） */
void     game_set_name(const char *comm);
uint64_t game_proc(void);
uint64_t game_task(void);
uint64_t game_base(void);

#endif /* PROCESS_H */