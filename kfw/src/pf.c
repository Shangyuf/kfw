#include "pf.h"
#include "physrw.h"
#include "klog.h"

#include <string.h>

/*
 * 内核 arm64e 链接期 __TEXT 起点，slide 即实际基址与它的差。
 */
#define KERNEL_LINK_BASE 0xfffffff007004000ULL
#define MH_FILESET       12
#define KERNEL_VM_MIN    0xfffffff000000000ULL
#define KERNEL_VM_MAX    0xfffffff100000000ULL
#define SLIDE_MAX        0x40000000ULL

pf_seg_t g_seg;

static uint64_t g_kbase_pa;

static bool read_phys(uint64_t pa, void *buf, size_t len)
{
    return physrw_read(pa, buf, len);
}

/* 解析头部，拿段区间（物理） */
static bool parse_segments(uint64_t hdr_pa)
{
    uint32_t h[6];
    if (!read_phys(hdr_pa, h, sizeof(h))) {
        return false;
    }
    if (h[0] != 0xcffeedcf && h[0] != 0xfeedfacf) {
        return false;
    }
    uint32_t ncmds = h[4];
    if (ncmds == 0 || ncmds > 0x100) {
        return false;
    }

    uint64_t off = hdr_pa + 32;
    memset(&g_seg, 0, sizeof(g_seg));

    for (uint32_t i = 0; i < ncmds; i++) {
        uint32_t cmd, csz;
        if (!read_phys(off, &cmd, 4) || !read_phys(off + 4, &csz, 4)) {
            return false;
        }
        if (csz < 8 || csz > 0x400) {
            return false;
        }
        if (cmd == 0x19) {
            char name[17];
            if (!read_phys(off + 8, name, 16)) {
                return false;
            }
            name[16] = 0;
            uint64_t fileoff = 0, filesize = 0;
            if (!read_phys(off + 40 + 8, &fileoff, 8) ||
                !read_phys(off + 40 + 16, &filesize, 8)) {
                return false;
            }
            if (strcmp(name, "__TEXT") == 0) {
                g_seg.text_pa = hdr_pa + fileoff;
                g_seg.text_size = filesize;
            } else if (strcmp(name, "__DATA") == 0) {
                g_seg.data_pa = hdr_pa + fileoff;
                g_seg.data_size = filesize;
            } else if (strcmp(name, "__LINKEDIT") == 0) {
                g_seg.linkedit_pa = hdr_pa + fileoff;
                g_seg.linkedit_size = filesize;
            }
        }
        off += csz;
    }
    KINF("段布局 text=%#llx/%#llx data=%#llx/%#llx linkedit=%#llx/%#llx",
         (unsigned long long)g_seg.text_pa, (unsigned long long)g_seg.text_size,
         (unsigned long long)g_seg.data_pa, (unsigned long long)g_seg.data_size,
         (unsigned long long)g_seg.linkedit_pa, (unsigned long long)g_seg.linkedit_size);
    return g_seg.text_size && g_seg.data_size;
}

/* 物理区间里找字符串 */
static uint64_t find_str_phys(uint64_t start, uint64_t len, const char *s)
{
    size_t n = strlen(s) + 1;
    uint8_t buf[0x4000 + 0x40];
    uint64_t end = start + len;

    for (uint64_t pa = start; pa < end; pa += 0x4000 - 0x20) {
        size_t chunk = (size_t)((end - pa > sizeof(buf)) ? sizeof(buf) : (end - pa));
        if (!read_phys(pa, buf, chunk)) {
            continue;
        }
        for (size_t i = 0; i + n <= chunk; i++) {
            if (memcmp(buf + i, s, n) == 0) {
                return pa + i;
            }
        }
    }
    return 0;
}

static uint64_t r64(uint64_t pa) { uint64_t v = 0; read_phys(pa, &v, 8); return v; }
static uint32_t r32(uint64_t pa) { uint32_t v = 0; read_phys(pa, &v, 4); return v; }

/*
 * 定 slide：用 kernproc->p_task 这条必须成立的指针关系做验证。
 * 正确 slide 下，p_task 换算出的物理页里能回指到 kernproc。
 */
static uint64_t try_slide(uint64_t comm_pa, uint64_t proc_pa)
{
    for (uint64_t s = 0; s <= SLIDE_MAX; s += 0x4000) {
        uint64_t base = KERNEL_LINK_BASE + s;
        uint64_t proc_va = base + (proc_pa - g_kbase_pa);

        /* 在 proc 头部 0x40 内找内核指针当 task 候选 */
        for (uint32_t o = 0; o < 0x60; o += 8) {
            uint64_t t_va = r64(proc_pa + o);
            if (t_va < KERNEL_VM_MIN || t_va > KERNEL_VM_MAX) {
                continue;
            }
            uint64_t t_pa = g_kbase_pa + (t_va - base);
            if (t_pa < g_seg.text_pa || t_pa > g_seg.data_pa + g_seg.data_size) {
                continue;
            }
            /* task 里必须有指向该 proc 的回指 */
            for (uint32_t b = 0; b < 0x200; b += 8) {
                if (r64(t_pa + b) == proc_va) {
                    uint32_t pid_off = 0;
                    for (uint32_t p = 8; p < 0x400; p += 4) {
                        if (r32(proc_pa + p) == 0) {
                            pid_off = p;
                            break;
                        }
                    }
                    if (!pid_off) {
                        continue;
                    }
                    g_off.kernel_slide = s;
                    g_off.kernel_base = base;
                    g_off.kernproc = proc_va;
                    g_off.proc_p_task = o;
                    g_off.task_bsd_info = b;
                    g_off.proc_p_pid = pid_off;
                    g_off.proc_p_comm = (uint32_t)(comm_pa - proc_pa);
                    (void)comm_pa;
                    KOK("slide 命中 %#llx base=%#llx proc_p_task=%#x bsd=%#x pid=%#x",
                        (unsigned long long)s, (unsigned long long)base, o, b, pid_off);
                    return s;
                }
            }
        }
    }
    return 0;
}

bool pf_derive(void)
{
    uint64_t comm_pa = 0, proc_pa = 0;
    uint64_t start = 0x40000000ULL, end = 0;

    if (!physrw_kernel_pa() || !physrw_map_pa()) {
        KERR("pf: 物理层未就绪");
        return false;
    }
    g_kbase_pa = physrw_kernel_pa();

    if (!parse_segments(g_kbase_pa)) {
        KERR("pf: 段解析失败");
        return false;
    }
    end = g_seg.text_pa + g_seg.text_size + g_seg.data_size;

    comm_pa = find_str_phys(g_seg.data_pa, g_seg.data_size, "kernel_task");
    if (!comm_pa) {
        comm_pa = find_str_phys(g_seg.data_pa, g_seg.data_size, "launchd");
        if (!comm_pa) {
            KERR("pf: 锚点字符串未找到");
            return false;
        }
    }
    KINF("pf: 锚点 %#llx", (unsigned long long)comm_pa);

    /* proc 基址向前推，取第一个能自洽的 */
    for (uint32_t back = 0; back < 0x600; back += 8) {
        uint64_t cand = comm_pa - back;
        uint64_t nxt = r64(cand);
        uint64_t prv = r64(cand + 8);
        if (nxt < KERNEL_VM_MIN || nxt > KERNEL_VM_MAX) {
            continue;
        }
        if (prv < KERNEL_VM_MIN || prv > KERNEL_VM_MAX) {
            continue;
        }
        proc_pa = cand;
        break;
    }
    if (!proc_pa) {
        KERR("pf: proc 基址推不出");
        return false;
    }

    if (!try_slide(comm_pa, proc_pa)) {
        KERR("pf: slide 未命中");
        return false;
    }

    g_off.kernel_base = g_off.kernel_base;
    g_off.text_size = g_seg.text_size;
    g_off.data_base = g_off.kernel_base + (g_seg.data_pa - g_kbase_pa);
    g_off.data_size = g_seg.data_size;
    g_off.linkedit_base = g_off.kernel_base + (g_seg.linkedit_pa - g_kbase_pa);
    g_off.page_shift = 14;
    g_off.calibrated = true;
    g_off.from_patchfinder = true;

    (void)start;
    (void)end;
    return true;
}