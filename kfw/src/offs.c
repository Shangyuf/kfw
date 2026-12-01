#include "offs.h"
#include "kutils.h"
#include "klog.h"

#include <string.h>

kfw_offs_t g_off;

#define PROC_SCAN_WIN   0x600u   /* proc 结构扫描窗口上限 */
#define TASK_SCAN_WIN   0x600u
#define CAL_MIN_NODES   5
#define CAL_MAX_NODES   24

static bool comm_printable(uint64_t proc)
{
    char buf[20];
    if (!kproc_comm(proc, buf, sizeof(buf)) || !buf[0]) {
        return false;
    }
    for (size_t i = 0; buf[i]; i++) {
        uint8_t c = (uint8_t)buf[i];
        if (c < 0x20 || c > 0x7e) {
            return false;
        }
    }
    return true;
}

/* 在内核 __DATA 里找字符串，返回其虚拟地址 */
static bool find_in_data(const char *s, uint64_t *out)
{
    size_t n = strlen(s) + 1;
    uint64_t start = g_off.data_base;
    uint64_t end = g_off.data_base + g_off.data_size;
    uint8_t buf[0x1000 + 0x40];

    if (!start || !end || end <= start) {
        return false;
    }

    for (uint64_t va = start; va < end; va += 0x1000 - 0x20) {
        size_t chunk = (size_t)((end - va > sizeof(buf)) ? sizeof(buf) : (end - va));
        if (!kread_buf(va, buf, chunk)) {
            continue;
        }
        for (size_t i = 0; i + n <= chunk; i++) {
            if (memcmp(buf + i, s, n) == 0) {
                *out = va + i;
                return true;
            }
        }
    }
    return false;
}

/* 沿 p_list 走一段，返回能连续走通的节点数 */
static int walk_score(uint64_t base, int expect_first_pid)
{
    uint64_t p = base;
    int n = 0;

    for (int i = 0; i < CAL_MAX_NODES; i++) {
        int pid = (int)kread32(p + g_off.proc_p_pid);
        if (pid < 0 || pid > 0xfffff) {
            break;
        }
        if (i == 0 && pid != expect_first_pid) {
            return 0;
        }
        if (!comm_printable(p)) {
            break;
        }
        n++;

        uint64_t next = kreadptr(p + g_off.proc_p_list_next);
        if (!next || next == base) {
            break;
        }
        if (!kaddr_is_kernel_ptr(next)) {
            break;
        }
        p = next;
    }
    return n;
}

/*
 * 用静态 proc 实例做锚点：__DATA 里 p_comm 的字符串是唯一可定位目标。
 * 从字符串地址往前推结构基址，靠三条独立约束筛：
 *   1. 头两个指针必须是内核指针（链表）
 *   2. 窗口内必须能找到一个等于预期 pid 的 32 位值
 *   3. 沿链表走通且每个节点 comm 可打印
 */
static bool calibrate_from_comm(const char *comm, int expect_pid, uint64_t *out_base,
                                uint32_t *out_pid_off, uint32_t *out_comm_off)
{
    uint64_t anchor = 0;
    int best_score = 0;
    uint64_t best_base = 0;
    uint32_t best_pid_off = 0;
    uint32_t best_comm_off = 0;

    if (!find_in_data(comm, &anchor)) {
        KDBG("锚点字符串 \"%s\" 不在 __DATA", comm);
        return false;
    }
    KDBG("锚点 \"%s\" @ %#llx", comm, (unsigned long long)anchor);

    if (anchor & 7) {
        /* 字符串起点不在 8 字节边界：向下对齐再试，comm 偏移需带上余量 */
    }

    for (uint32_t back = 0; back < PROC_SCAN_WIN; back += 8) {
        uint64_t base = (anchor - back) & ~7ULL;
        if ((anchor - base) >= PROC_SCAN_WIN) {
            break;
        }

        uint64_t next = kreadptr(base + 0);
        uint64_t prev = kreadptr(base + 8);
        if (!kaddr_is_kernel_ptr(next) || !kaddr_is_kernel_ptr(prev)) {
            continue;
        }

        uint32_t pid_off = kfind_u32(base, 8, PROC_SCAN_WIN, (uint32_t)expect_pid, 4);
        if (!pid_off) {
            continue;
        }

        g_off.proc_p_pid = pid_off;
        g_off.proc_p_comm = (uint32_t)(anchor - base);
        g_off.proc_p_list_next = 0;
        g_off.proc_p_list_prev = 8;

        int score = walk_score(base, expect_pid);
        KDBG("候选 base=%#llx pid_off=%#x comm_off=%#x score=%d",
             (unsigned long long)base, pid_off, g_off.proc_p_comm, score);

        if (score > best_score) {
            best_score = score;
            best_base = base;
            best_pid_off = pid_off;
            best_comm_off = (uint32_t)(anchor - base);
        }
    }

    if (best_score < CAL_MIN_NODES) {
        KERR("校准失败：最好候选只走通 %d 个节点", best_score);
        return false;
    }

    *out_base = best_base;
    *out_pid_off = best_pid_off;
    *out_comm_off = best_comm_off;
    KOK("proc 锚定 %#llx（%d 节点，pid=%#x，comm=%#x）",
        (unsigned long long)best_base, best_score, best_pid_off, best_comm_off);
    return true;
}

/* 从已知 proc 反推 task：task->bsd_info 回指 proc */
static bool derive_task(uint64_t proc)
{
    for (uint32_t off = 8; off < TASK_SCAN_WIN; off += 8) {
        uint64_t t = kreadptr(proc + off);
        if (!kaddr_is_kernel_ptr(t) || t == proc) {
            continue;
        }
        uint32_t bsd = kfind_backref(t, 0, TASK_SCAN_WIN, 8, proc);
        if (!bsd) {
            continue;
        }
        g_off.proc_p_task = off;
        g_off.task_bsd_info = bsd;
        KOK("task 反推成功：proc+%#x -> %#llx，bsd_info 偏移 %#x",
            off, (unsigned long long)t, bsd);
        return true;
    }
    KERR("task 反推失败");
    return false;
}

/* vm_map 结构特征：hdr.links.next 有效，且 start < end */
static bool map_looks_valid(uint64_t m)
{
    uint64_t e = kreadptr(m + 8);
    if (!kaddr_is_kernel_ptr(e)) {
        return false;
    }
    uint64_t start = kread64(m + 0x10);
    uint64_t end = kread64(m + 0x18);
    if (start >= end) {
        return false;
    }
    if (end > 0x10000000000ULL) {
        return false;
    }
    return true;
}

static bool derive_map_and_space(uint64_t task)
{
    bool got_map = false, got_space = false;

    for (uint32_t off = 0; off < 0x200; off += 8) {
        uint64_t p = kreadptr(task + off);
        if (!kaddr_is_kernel_ptr(p) || p == task) {
            continue;
        }
        if (!got_map && map_looks_valid(p)) {
            g_off.task_map = off;
            got_map = true;
            KOK("vm_map 命中：task+%#x", off);
        }
        if (!got_space) {
            uint32_t back = kfind_backref(p, 0, 0x200, 8, task);
            if (back) {
                g_off.task_itk_space = off;
                got_space = true;
                KOK("itk_space 命中：task+%#x（is_task 偏移 %#x）", off, back);
            }
        }
        if (got_map && got_space) {
            return true;
        }
    }
    return got_map;
}

static bool derive_pmap(uint64_t task)
{
    uint64_t map = kreadptr(task + g_off.task_map);
    if (!kaddr_is_kernel_ptr(map)) {
        return false;
    }

    for (uint32_t off = 0; off < 0x100; off += 8) {
        uint64_t pm = kreadptr(map + off);
        if (!kaddr_is_kernel_ptr(pm)) {
            continue;
        }
        for (uint32_t to = 0; to < 0x80; to += 8) {
            uint64_t ttep = kreadptr(pm + to);
            if (!kaddr_is_kernel_ptr(ttep)) {
                continue;
            }
            /* 根页表必须是页对齐且落在内核静态区 */
            if ((ttep & 0x3fff) != 0) {
                continue;
            }
            if (ttep < g_off.kernel_base) {
                continue;
            }
            g_off.pmap_ttep = to;
            KOK("pmap 命中：map+%#x ttep+%#x = %#llx", off, to, (unsigned long long)ttep);
            return true;
        }
    }
    KERR("pmap 定位失败");
    return false;
}

bool offs_load_patchfinder(const kfw_offs_t *src)
{
    if (!src) {
        return false;
    }
    kfw_offs_t tmp = *src;
    tmp.calibrated = true;
    tmp.from_patchfinder = true;
    /* 保留后端已填的映像布局 */
    tmp.kernel_base = g_off.kernel_base;
    tmp.kernel_slide = g_off.kernel_slide;
    tmp.text_size = g_off.text_size;
    tmp.data_base = g_off.data_base;
    tmp.data_size = g_off.data_size;
    g_off = tmp;
    return offs_verify();
}

bool offs_calibrate(void)
{
    uint64_t base = 0;
    uint32_t pid_off = 0, comm_off = 0;

    if (g_off.calibrated) {
        return true;
    }
    if (!g_off.kernel_base || !g_off.data_base || !g_off.data_size) {
        KERR("校准前置缺失：后端未填映像布局");
        return false;
    }

    /* kernproc 优先（pid 0），不行再试 initproc（pid 1） */
    if (!calibrate_from_comm("kernel_task", 0, &base, &pid_off, &comm_off) &&
        !calibrate_from_comm("launchd", 1, &base, &pid_off, &comm_off)) {
        KERR("proc 锚定失败");
        return false;
    }

    g_off.kernproc = base;
    g_off.proc_p_pid = pid_off;
    g_off.proc_p_comm = comm_off;
    g_off.proc_p_list_next = 0;
    g_off.proc_p_list_prev = 8;
    g_off.proc_win = (uint32_t)PROC_SCAN_WIN;

    if (!derive_task(base) || !derive_map_and_space(kreadptr(base + g_off.proc_p_task))) {
        KERR("task 层校准失败");
        return false;
    }
    if (!derive_pmap(kreadptr(base + g_off.proc_p_task))) {
        return false;
    }

    if (!g_off.page_shift) {
        g_off.page_shift = 14; /* iOS arm64 默认 16K */
    }

    g_off.calibrated = true;
    return offs_verify();
}

bool offs_verify(void)
{
    if (!g_off.kernproc) {
        return false;
    }
    if (kproc_pid(g_off.kernproc) != 0 && kproc_pid(g_off.kernproc) != 1) {
        KERR("verify: kernproc pid 异常");
        return false;
    }
    if (!comm_printable(g_off.kernproc)) {
        KERR("verify: kernproc comm 不可打印");
        return false;
    }
    if (walk_score(g_off.kernproc, kproc_pid(g_off.kernproc)) < CAL_MIN_NODES) {
        KERR("verify: 链表走不通");
        return false;
    }
    uint64_t t = kproc_task(g_off.kernproc);
    if (!kaddr_is_kernel_ptr(t) || kreadptr(t + g_off.task_bsd_info) != g_off.kernproc) {
        KERR("verify: task 回指不成立");
        return false;
    }
    uint64_t m = kreadptr(t + g_off.task_map);
    if (!map_looks_valid(m)) {
        KERR("verify: vm_map 不成立");
        return false;
    }
    return true;
}

void offs_dump(void)
{
    KINF("---- offsets ----");
    KINF("kernel_base   %#llx  slide %#llx", (unsigned long long)g_off.kernel_base,
         (unsigned long long)g_off.kernel_slide);
    KINF("data          %#llx + %#llx", (unsigned long long)g_off.data_base,
         (unsigned long long)g_off.data_size);
    KINF("kernproc      %#llx", (unsigned long long)g_off.kernproc);
    KINF("proc: list %#x/%#x pid %#x comm %#x task %#x",
         g_off.proc_p_list_next, g_off.proc_p_list_prev,
         g_off.proc_p_pid, g_off.proc_p_comm, g_off.proc_p_task);
    KINF("task: map %#x space %#x bsd %#x",
         g_off.task_map, g_off.task_itk_space, g_off.task_bsd_info);
    KINF("pmap ttep %#x  page_shift %u  patchfinder=%d",
         g_off.pmap_ttep, g_off.page_shift, g_off.from_patchfinder);
    KINF("-----------------");
}