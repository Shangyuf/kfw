#ifndef KUTILS_H
#define KUTILS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "krw.h"
#include "offs.h"

/* ARM64 内核指针合法性：PAC 掩码后必须落在内核取指/数据区 */
bool     kaddr_is_kernel_ptr(uint64_t p);
uint64_t kptr_strip(uint64_t p);      /* 剥 PAC，保留低 48 位 */
uint64_t kptr_sign_bits(uint64_t p);  /* 取 PAC 高位，用于回填 */

void khexdump(uint64_t addr, size_t len);
void kdump_buf(const char *tag, uint64_t addr, const void *buf, size_t len);

/* 进程链表遍历：起点 kernproc，环形链表，自带环检测 */
typedef int (*kproc_cb)(uint64_t proc, void *ctx);
int      kproc_walk(kproc_cb cb, void *ctx);

uint64_t kproc_by_pid(int pid);
uint64_t kproc_by_comm(const char *comm);
int      kproc_pid(uint64_t proc);
uint64_t kproc_task(uint64_t proc);
bool     kproc_comm(uint64_t proc, char *out, size_t cap);

/* 结构内找字段：在 [lo, hi) 窗口里按 step 扫描，返回首个命中的偏移，0 表示未命中 */
uint32_t kfind_u32(uint64_t base, uint32_t lo, uint32_t hi, uint32_t want, uint32_t step);
uint32_t kfind_kptr(uint64_t base, uint32_t lo, uint32_t hi, uint32_t step);
uint32_t kfind_backref(uint64_t base, uint32_t lo, uint32_t hi, uint32_t step, uint64_t want);

#endif /* KUTILS_H */