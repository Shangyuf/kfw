#include "rcall.h"
#include "process.h"
#include "pmap.h"
#include "physrw.h"
#include "kutils.h"
#include "klog.h"
#include "offs.h"
#include "throffs.h"

#include <string.h>
#include <unistd.h>

#define USR_LO 0x100000000ULL
#define USR_HI 0x200000000ULL

static uint64_t game_pmap2(void)
{
    uint64_t t = game_task();
    return t ? kreadptr(t + g_off.task_map) : 0;
}

/* task->threads 队列头：找第一个 entry 的 thread->task 回指 task 的字段 */
static uint32_t find_threads_off(uint64_t task)
{
    for (uint32_t o = 0x20; o < 0x400; o += 8) {
        uint64_t head = kreadptr(task + o);
        if (!kaddr_is_kernel_ptr(head)) {
            continue;
        }
        uint64_t t0 = kreadptr(head);
        if (!kaddr_is_kernel_ptr(t0)) {
            continue;
        }
        if (kreadptr(t0 + THREAD_OFF_TASK) == task) {
            return o;
        }
    }
    return 0;
}

/* 在 thread 结构里定位 machine 区：pc 落在用户代码段、cpsr 低 4 位为 0 */
static uint32_t find_machine_off(uint64_t thread)
{
    for (uint32_t o = 0x20; o < 0x200; o += 8) {
        uint64_t pc = kreadptr(thread + o + MACHINE_OFF_PC);
        if (pc < USR_LO || pc > USR_HI) {
            continue;
        }
        uint64_t sp = kreadptr(thread + o + MACHINE_OFF_SP);
        if (sp < USR_LO || sp > USR_HI) {
            continue;
        }
        uint64_t cpsr = kreadptr(thread + o + MACHINE_OFF_CPSR);
        if ((cpsr & 0xf) != 0) {
            continue;
        }
        return o;
    }
    return 0;
}

static void emit_movz(uint32_t *p, int rd, uint16_t imm, int hw)
{
    p[0] = 0xD2800000u | ((uint32_t)hw << 21) | ((uint32_t)imm << 5) | (uint32_t)rd;
}

static void emit_movk(uint32_t *p, int rd, uint16_t imm, int hw)
{
    p[0] = 0xF2800000u | ((uint32_t)hw << 21) | ((uint32_t)imm << 5) | (uint32_t)rd;
}

static void emit_mov64(uint32_t **pp, int rd, uint64_t v)
{
    uint32_t *p = *pp;
    for (int hw = 0; hw < 4; hw++) {
        uint16_t part = (uint16_t)((v >> (hw * 16)) & 0xffff);
        if (hw == 0) {
            emit_movz(p, rd, part, 0);
        } else if (part) {
            emit_movk(p, rd, part, hw);
        }
        p++;
    }
    *pp = p;
}

bool rcall_inject(const char *dylib_path)
{
    uint64_t task = game_task();
    uint64_t pmap = game_pmap2();
    uint64_t dlopen_addr;
    uint32_t threads_off, mach_off;
    uint64_t thread, head;
    uint8_t saved[MACHINE_SIZE];
    uint32_t stub[16];
    uint32_t *p = stub;
    uint64_t path_len;
    uint64_t stack_va = 0, stub_va = 0, path_va = 0;

    if (!task || !pmap) {
        KERR("注入：游戏未找到");
        return false;
    }

    threads_off = find_threads_off(task);
    if (!threads_off) {
        KERR("注入：threads 偏移未定位");
        return false;
    }
    head = kreadptr(task + threads_off);
    thread = kreadptr(head);
    if (!kaddr_is_kernel_ptr(thread)) {
        KERR("注入：无目标线程");
        return false;
    }
    mach_off = find_machine_off(thread);
    if (!mach_off) {
        KERR("注入：machine 偏移未定位");
        return false;
    }
    KINF("注入：thread=%#llx machine=%#x", (unsigned long long)thread, mach_off);

    dlopen_addr = rcall_resolve("libdyld.dylib", "_dlopen");
    if (!dlopen_addr) {
        return false;
    }

    if (!kread_buf(thread + mach_off, saved, MACHINE_SIZE)) {
        KERR("注入：状态备份失败");
        return false;
    }

    uint64_t sp = 0;
    memcpy(&sp, saved + MACHINE_OFF_SP, 8);
    stack_va = (sp & ~0x3fffULL);

    /* 在当前栈页内取两块空地 */
    path_va = stack_va + 0x100;
    stub_va = stack_va + 0x200;
    path_len = strlen(dylib_path) + 1;
    if (path_len > 0x100) {
        KERR("注入：路径过长");
        return false;
    }

    if (!pmap_write_user(pmap, path_va, dylib_path, path_len)) {
        KERR("注入：路径写入失败");
        return false;
    }

    /* 构造：x0=path, x1=RTLD_NOW, x9=dlopen, blr x9, brk #1 */
    emit_mov64(&p, 0, path_va);
    emit_movz(p++, 1, 2, 0);
    emit_mov64(&p, 9, dlopen_addr);
    *p++ = 0xD63F0120u; /* blr x9 */
    *p++ = 0xD4200020u; /* brk #1 */
    *p++ = 0xD4200020u;
    if (!pmap_write_user(pmap, stub_va, stub, (size_t)((uint8_t *)p - (uint8_t *)stub))) {
        KERR("注入：stub 写入失败");
        return false;
    }

    /* 改线程状态 */
    uint64_t newpc = stub_va, newlr = stub_va + 0x10;
    kwriteptr(thread + mach_off + MACHINE_OFF_PC, newpc);
    kwriteptr(thread + mach_off + MACHINE_OFF_LR, newlr);
    kwriteptr(thread + mach_off + MACHINE_OFF_SP, stack_va + 0x800);

    usleep(400 * 1000);

    /* 还原 */
    kwrite_buf(thread + mach_off, saved, MACHINE_SIZE);
    KOK("注入：dlopen(%s) 已执行", dylib_path);
    return true;
}