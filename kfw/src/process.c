#include "process.h"
#include "kutils.h"
#include "klog.h"
#include "offs.h"
#include "pmap.h"
#include "physrw.h"
#include "sock.h"

#include <string.h>

static char     g_game_name[32] = "CounterFlame";
static uint64_t g_game_proc;
static uint64_t g_game_task;

void game_set_name(const char *comm)
{
    if (comm) {
        snprintf(g_game_name, sizeof(g_game_name), "%s", comm);
    }
}

struct sfind {
    int      pid;
    const char *comm;
    uint64_t hit;
};

static int sfind_cb(uint64_t proc, void *ctx)
{
    struct sfind *c = ctx;
    if (c->pid >= 0) {
        if (kproc_pid(proc) == c->pid) {
            c->hit = proc;
            return 1;
        }
    }
    if (c->comm) {
        char comm[32] = {0};
        if (kproc_comm(proc, comm, sizeof(comm)) && strcmp(comm, c->comm) == 0) {
            c->hit = proc;
            return 1;
        }
    }
    return 0;
}

uint64_t proc_by_comm(const char *comm)
{
    struct sfind c = { -1, comm, 0 };
    kproc_walk(sfind_cb, &c);
    return c.hit;
}

uint64_t proc_by_pid(int pid)
{
    struct sfind c = { pid, NULL, 0 };
    kproc_walk(sfind_cb, &c);
    return c.hit;
}

uint64_t proc_task_addr(uint64_t proc)
{
    return kreadptr(proc + g_off.proc_p_task);
}

int proc_pid_of(uint64_t proc)
{
    return kproc_pid(proc);
}

uint64_t game_proc(void)
{
    if (g_game_proc && proc_pid_of(g_game_proc) > 0) {
        return g_game_proc;
    }
    g_game_proc = proc_by_comm(g_game_name);
    if (g_game_proc) {
        KOK("游戏进程 %s pid=%d proc=%#llx", g_game_name,
            proc_pid_of(g_game_proc), (unsigned long long)g_game_proc);
    }
    return g_game_proc;
}

uint64_t game_task(void)
{
    if (!g_game_proc) {
        game_proc();
    }
    if (!g_game_proc) {
        return 0;
    }
    if (!g_game_task) {
        g_game_task = proc_task_addr(g_game_proc);
        if (g_game_task) {
            KOK("游戏 task = %#llx", (unsigned long long)g_game_task);
        }
    }
    return g_game_task;
}

/* 游戏主镜像 __TEXT 的加载基址：扫它自己的 vm_map 找 Mach-O 头 */
uint64_t game_base(void)
{
    uint64_t task = game_task();
    uint64_t map = 0;

    if (!task) {
        return 0;
    }
    map = kreadptr(task + g_off.task_map);
    if (!map) {
        return 0;
    }

    /* 用户区间从 0x100000000 起步扫，找 MH_MAGIC_64 */
    uint64_t pmap = kreadptr(map + 0x8); /* 作为备用，主判定用 pmap_va_to_pa */
    (void)pmap;

    for (uint64_t va = 0x100000000ULL; va < 0x200000000ULL; va += 0x100000) {
        uint32_t magic = 0;
        if (!pmap_read_user(map, va, &magic, 4)) {
            continue;
        }
        if (magic == 0xfeedfacf) {
            KOK("游戏基址 %#llx", (unsigned long long)va);
            return va;
        }
    }
    return 0;
}