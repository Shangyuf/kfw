#include "rcall.h"
#include "process.h"
#include "pmap.h"
#include "physrw.h"
#include "kutils.h"
#include "klog.h"
#include "offs.h"
#include "throffs.h"
#include "trie.h"

#include <stdlib.h>
#include <string.h>

/* 用户态镜像扫描上限，够覆盖主可执行与系统框架 */
#define IMG_SCAN_LO 0x100000000ULL
#define IMG_SCAN_HI 0x110000000ULL

static uint64_t game_pmap(void)
{
    uint64_t task = game_task();
    if (!task) {
        return 0;
    }
    return kreadptr(task + g_off.task_map);
}

/* 在目标进程里按 dylib 名找镜像基址 */
static uint64_t img_find(uint64_t pmap, const char *name)
{
    for (uint64_t va = IMG_SCAN_LO; va < IMG_SCAN_HI; va += 0x4000) {
        uint32_t magic = 0;
        if (!pmap_read_user(pmap, va, &magic, 4)) {
            continue;
        }
        if (magic != 0xfeedfacf) {
            continue;
        }
        uint32_t ncmds = 0;
        if (!pmap_read_user(pmap, va + 16, &ncmds, 4) || !ncmds || ncmds > 0x800) {
            continue;
        }
        uint64_t off = va + 32;
        for (uint32_t i = 0; i < ncmds; i++) {
            uint32_t cmd = 0, csz = 0;
            if (!pmap_read_user(pmap, off, &cmd, 4) ||
                !pmap_read_user(pmap, off + 4, &csz, 4)) {
                break;
            }
            if (csz < 8 || csz > 0x400) {
                break;
            }
            if (cmd == 0xc || cmd == 0x18 || cmd == 0x1f) {
                char buf[256] = {0};
                size_t n = csz - 8 > sizeof(buf) - 1 ? sizeof(buf) - 1 : csz - 8;
                if (pmap_read_user(pmap, off + 8, buf, n)) {
                    if (strstr(buf, name)) {
                        return va;
                    }
                }
            }
            off += csz;
        }
    }
    return 0;
}

/* 在镜像的导出表里按名字找符号 */
static uint64_t img_symbol(uint64_t pmap, uint64_t base, const char *sym)
{
    uint32_t ncmds = 0;
    if (!pmap_read_user(pmap, base + 16, &ncmds, 4) || !ncmds || ncmds > 0x800) {
        return 0;
    }
    uint64_t off = base + 32;
    for (uint32_t i = 0; i < ncmds; i++) {
        uint32_t cmd = 0, csz = 0;
        if (!pmap_read_user(pmap, off, &cmd, 4) || !pmap_read_user(pmap, off + 4, &csz, 4)) {
            break;
        }
        if (csz < 8) {
            break;
        }
        if (cmd == 0x80000033) {
            uint32_t dataoff = 0, datasize = 0;
            if (!pmap_read_user(pmap, off + 8, &dataoff, 4) ||
                !pmap_read_user(pmap, off + 12, &datasize, 4)) {
                return 0;
            }
            if (!datasize || datasize > 0x400000) {
                return 0;
            }
            uint8_t *trie = malloc(datasize);
            if (!trie) {
                return 0;
            }
            if (!pmap_read_user(pmap, base + dataoff, trie, datasize)) {
                free(trie);
                return 0;
            }
            uint64_t result = trie_lookup(trie, datasize, sym);
            free(trie);
            return result;
        }
        off += csz;
    }
    return 0;
}

uint64_t rcall_resolve(const char *dylib, const char *sym)
{
    uint64_t pmap = game_pmap();
    if (!pmap) {
        return 0;
    }
    uint64_t base = img_find(pmap, dylib);
    if (!base) {
        KERR("rcall: 镜像 %s 未找到", dylib);
        return 0;
    }
    KINF("rcall: 镜像 %s @ %#llx", dylib, (unsigned long long)base);
    uint64_t off = img_symbol(pmap, base, sym);
    if (!off) {
        KERR("rcall: 符号 %s 未找到", sym);
        return 0;
    }
    KOK("rcall: %s = %#llx", sym, (unsigned long long)(base + off));
    return base + off;
}