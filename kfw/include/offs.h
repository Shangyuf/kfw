#ifndef OFFS_H
#define OFFS_H

#include <stdint.h>
#include <stdbool.h>

/*
 * 全部 offsets 运行时自校准，不硬编码在任何 iOS 版本上。
 *
 * 校准来源优先级：
 *   1. 注入阶段由 patchfinder 从目标设备 kernelcache 解析出的表（权威，Part 3）
 *   2. 运行时结构扫描 + 自校验（本文件，兜底）
 * 两者结果必须互相印证，不一致直接失败，不做「大概是这个」。
 */
typedef struct kfw_offs {
    /* 内核映像布局（由平台后端在 init 里填） */
    uint64_t kernel_base;    /* kernel __TEXT 虚拟地址 */
    uint64_t kernel_slide;
    uint64_t text_size;
    uint64_t data_base;      /* kernel __DATA 虚拟地址 */
    uint64_t data_size;
    uint64_t linkedit_base;

    /* 关键数据符号 */
    uint64_t kernproc;       /* struct proc *（静态实例，pid 0） */
    uint64_t allproc;        /* LIST_HEAD(allproc) */
    uint64_t kernel_task;    /* struct task *（静态实例） */
    uint64_t kernel_map;     /* kernel 的 vm_map */

    /* struct proc 字段偏移 */
    uint32_t proc_p_list_next;   /* 0x00 */
    uint32_t proc_p_list_prev;   /* 0x08 */
    uint32_t proc_p_pid;
    uint32_t proc_p_comm;        /* char[] 起点 */
    uint32_t proc_p_task;
    uint32_t proc_p_ucred;
    uint32_t proc_p_flag;
    uint32_t proc_win;           /* 扫描窗口，用于边界校验 */

    /* struct task 字段偏移 */
    uint32_t task_map;           /* vm_map_t */
    uint32_t task_itk_space;
    uint32_t task_threads;
    uint32_t task_bsd_info;      /* 回指 struct proc *，用于反向验证 */
    uint32_t task_ref_count;

    /* struct pmap */
    uint32_t pmap_ttep;
    uint32_t pmap_size;

    uint32_t page_shift;         /* 12 = 4K，14 = 16K；按设备探测 */

    bool     calibrated;
    bool     from_patchfinder;
} kfw_offs_t;

extern kfw_offs_t g_off;

/* 由 patchfinder 产出的表调用；返回 false 表示整体不可信 */
bool offs_load_patchfinder(const kfw_offs_t *src);

/* 运行时结构扫描自校准：只用 kernproc 静态实例做锚点，全程自校验 */
bool offs_calibrate(void);

/* 单独校验当前 g_off 是否与内核实况一致（每次 bump 后都要跑） */
bool offs_verify(void);

void offs_dump(void);

#endif /* OFFS_H */