#include "kfw.h"
#include "process.h"
#include "pmap.h"
#include "physrw.h"
#include "kutils.h"
#include "klog.h"
#include "offs.h"

/* 心友样本的 ABI，保持同名同签名，外部 dylib 可原样调用 */
__attribute__((visibility("default")))
uint64_t remote_read(uint64_t pid_or_task, uint64_t addr, void *buf, uint64_t len)
{
    uint64_t task = pid_or_task;
    uint64_t done = 0;

    if (!kaddr_is_kernel_ptr(task)) {
        uint64_t proc = proc_by_pid((int)task);
        task = proc ? proc_task_addr(proc) : 0;
    }
    if (!task) {
        return 0;
    }
    uint64_t map = kreadptr(task + g_off.task_map);
    if (!map) {
        return 0;
    }
    while (done < len) {
        uint64_t n = len - done;
        if (n > 0x1000) {
            n = 0x1000;
        }
        if (!pmap_read_user(map, addr + done, (uint8_t *)buf + done, (size_t)n)) {
            break;
        }
        done += n;
    }
    return done;
}

__attribute__((visibility("default")))
uint64_t remote_read64(uint64_t pid_or_task, uint64_t addr)
{
    uint64_t v = 0;
    if (remote_read(pid_or_task, addr, &v, 8) != 8) {
        return 0;
    }
    return v;
}

__attribute__((visibility("default")))
uint32_t remote_write_float(uint64_t pid_or_task, uint64_t addr, float val)
{
    uint32_t raw;
    memcpy(&raw, &val, 4);

    uint64_t task = pid_or_task;
    if (!kaddr_is_kernel_ptr(task)) {
        uint64_t proc = proc_by_pid((int)task);
        task = proc ? proc_task_addr(proc) : 0;
    }
    if (!task) {
        return 0;
    }
    uint64_t map = kreadptr(task + g_off.task_map);
    if (!map) {
        return 0;
    }
    return pmap_write_user(map, addr, &raw, 4) ? raw : 0;
}

__attribute__((visibility("default")))
uint64_t cfm_taskAddr(void)
{
    return game_task();
}

__attribute__((visibility("default")))
uint64_t getGame(void)
{
    return game_base();
}