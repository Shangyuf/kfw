#include "pmap.h"
#include "physrw.h"
#include "krw.h"
#include "klog.h"

#include <string.h>

/* 用户空间写：走页表拿物理，再直接写物理 */
bool pmap_write_user(uint64_t pmap, uint64_t va, const void *buf, size_t len)
{
    const uint8_t *src = buf;
    size_t done = 0;

    while (done < len) {
        uint64_t cur = va + done;
        uint64_t pa = pmap_va_to_pa(pmap, cur);
        if (!pa) {
            return false;
        }
        uint64_t page_left = (pmap_granule() == 14 ? 0x4000ULL : 0x1000ULL)
                             - (pa & (pmap_granule() == 14 ? 0x3fffULL : 0xfffULL));
        size_t n = (size_t)((len - done) < page_left ? (len - done) : page_left);
        if (!physrw_write(pa, src + done, n)) {
            return false;
        }
        done += n;
    }
    return true;
}