#include "pmap.h"
#include "physrw.h"
#include "klog.h"
#include "offs.h"

#include <string.h>

static pmap_read_fn g_rd;
static uint32_t     g_shift = 14;

void pmap_set_reader(pmap_read_fn rd) { g_rd = rd; }
void pmap_set_granule(uint32_t shift)
{
    if (shift == 12 || shift == 14) {
        g_shift = shift;
    }
}
uint32_t pmap_granule(void) { return g_shift; }

/* 页表项标志 */
#define PTE_VALID   0x1ULL
#define PTE_TYPE    0x2ULL
#define PTE_ADDR    0x0000fffffffff000ULL

static bool table_read(uint64_t addr, uint64_t *out)
{
    if (!g_rd || !addr) {
        return false;
    }
    return g_rd(addr, out, 8);
}

/*
 * 16K 粒度：va[47:36] L1(2bit 但通常 3 层表首层用 11 位，见下)
 * 实际 XNU arm64 16K 使用 4 层里的第 2/3/4 级：L1 索引 = va>>36（2 位，
 * 基址本身已对齐 4 层表的偏移），这里从 pmap 的 ttep 直接走 L2/L3。
 */
static uint64_t walk_16k(uint64_t ttep, uint64_t va)
{
    uint64_t ent = 0;

    uint64_t l2 = ttep + ((va >> 25) & 0x7ff) * 8;
    if (!table_read(l2, &ent) || !(ent & PTE_VALID)) {
        return 0;
    }
    if ((ent & PTE_TYPE) == 0) {
        /* 块映射：直接落在 L2 */
        uint64_t blk = ent & PTE_ADDR;
        if (blk) {
            return blk + (va & 0x1ffffffULL);
        }
        return 0;
    }

    uint64_t l3 = (ent & PTE_ADDR) + ((va >> 14) & 0x7ff) * 8;
    if (!table_read(l3, &ent) || !(ent & PTE_VALID)) {
        return 0;
    }
    if ((ent & PTE_TYPE) == 0) {
        return 0;
    }
    uint64_t page = ent & PTE_ADDR;
    if (!page) {
        return 0;
    }
    return page + (va & 0x3fffULL);
}

static uint64_t walk_4k(uint64_t ttep, uint64_t va)
{
    uint64_t ent = 0;

    uint64_t l2 = ttep + ((va >> 30) & 0x1ff) * 8;
    if (!table_read(l2, &ent) || !(ent & PTE_VALID)) {
        return 0;
    }
    if ((ent & PTE_TYPE) == 0) {
        return (ent & PTE_ADDR) + (va & 0x3fffffffULL);
    }

    uint64_t l3 = (ent & PTE_ADDR) + ((va >> 21) & 0x1ff) * 8;
    if (!table_read(l3, &ent) || !(ent & PTE_VALID)) {
        return 0;
    }
    if ((ent & PTE_TYPE) == 0) {
        return (ent & PTE_ADDR) + (va & 0x1fffffULL);
    }

    uint64_t l4 = (ent & PTE_ADDR) + ((va >> 12) & 0x1ff) * 8;
    if (!table_read(l4, &ent) || !(ent & PTE_VALID)) {
        return 0;
    }
    uint64_t page = ent & PTE_ADDR;
    if (!page) {
        return 0;
    }
    return page + (va & 0xfffULL);
}

uint64_t pmap_va_to_pa(uint64_t pmap, uint64_t va)
{
    uint64_t ttep = 0;

    if (!pmap || !g_rd) {
        return 0;
    }
    if (!g_rd(pmap + g_off.pmap_ttep, &ttep, 8)) {
        return 0;
    }
    if ((ttep & 0x3fff) != 0 && g_shift == 14) {
        ttep &= ~0x3fffULL;
    }
    if (g_shift == 14) {
        return walk_16k(ttep, va);
    }
    return walk_4k(ttep, va);
}

bool pmap_read_user(uint64_t pmap, uint64_t va, void *buf, size_t len)
{
    uint8_t *dst = buf;
    size_t done = 0;

    while (done < len) {
        uint64_t cur = va + done;
        uint64_t pa = pmap_va_to_pa(pmap, cur);
        if (!pa) {
            return false;
        }
        uint64_t page_left = (g_shift == 14 ? 0x4000ULL : 0x1000ULL)
                             - (pa & (g_shift == 14 ? 0x3fffULL : 0xfffULL));
        size_t n = (size_t)((len - done) < page_left ? (len - done) : page_left);
        if (!physrw_read(pa, dst + done, n)) {
            return false;
        }
        done += n;
    }
    return true;
}