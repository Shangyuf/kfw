#ifndef PMAP_H
#define PMAP_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * 页表走查。iOS arm64 主流是 16K 粒度，老设备 4K。
 * 三层表：L1(2 bit) → L2(11) → L3(11) + 页内 14 位（16K）或
 *         L1(9) → L2(9) → L3(9) + 页内 12 位（4K）
 */

typedef bool (*pmap_read_fn)(uint64_t kaddr, void *buf, size_t len);

void     pmap_set_reader(pmap_read_fn rd);
void     pmap_set_granule(uint32_t shift);   /* 12 或 14 */
uint32_t pmap_granule(void);

/* 用当前任务的 pmap 做 VA→PA；失败返回 0 */
uint64_t pmap_va_to_pa(uint64_t pmap, uint64_t va);

/* 用目标 pmap 读一段用户内存（走页表 + 物理读） */
bool     pmap_read_user(uint64_t pmap, uint64_t va, void *buf, size_t len);
bool     pmap_write_user(uint64_t pmap, uint64_t va, const void *buf, size_t len);

#endif /* PMAP_H */