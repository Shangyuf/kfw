#ifndef PF_H
#define PF_H

#include <stdint.h>
#include <stdbool.h>
#include "offs.h"

/*
 * 从内核物理映像里解出 slide、段布局、kernproc 与字段偏移。
 * 全程只走物理读，不依赖任何先验地址。
 *
 * 产出直接写进 g_off；返回 false 表示整体不可信。
 */
bool pf_derive(void);

/* 段布局（解析头部后填充） */
typedef struct pf_seg {
    uint64_t text_pa, text_size;
    uint64_t data_pa, data_size;
    uint64_t linkedit_pa, linkedit_size;
} pf_seg_t;

extern pf_seg_t g_seg;

#endif /* PF_H */