#include "kfw.h"
#include "physrw.h"
#include "pf.h"
#include "krw.h"
#include "klog.h"
#include "pmap.h"

/*
 * 后端接线：把「内核 VA」翻译成物理地址，再走 socket 原语。
 * 两条映射：
 *   1. 内核映像本身 —— kva - kernel_base + kernel_pa
 *   2. physmap 线性窗口 —— kva - window
 */

static bool va_to_pa(uint64_t kva, uint64_t *out)
{
    uint64_t base = g_off.kernel_base;
    uint64_t win = physrw_window();

    if (base && kva >= base) {
        uint64_t span = g_off.text_size + g_off.data_size + 0x4000000ULL;
        if (kva - base < span) {
            *out = physrw_kernel_pa() + (kva - base);
            return true;
        }
    }
    if (win && kva >= win) {
        *out = kva - win;
        return true;
    }
    return false;
}

static bool be_kread(uint64_t kaddr, void *buf, size_t len)
{
    uint8_t *dst = buf;
    size_t done = 0;

    while (done < len) {
        uint64_t pa = 0;
        if (!va_to_pa(kaddr + done, &pa)) {
            return false;
        }
        size_t n = len - done;
        if (n > 0x1000) {
            n = 0x1000;
        }
        if (!physrw_read(pa, dst + done, n)) {
            return false;
        }
        done += n;
    }
    return true;
}

static bool be_kwrite(uint64_t kaddr, const void *buf, size_t len)
{
    const uint8_t *src = buf;
    size_t done = 0;

    while (done < len) {
        uint64_t pa = 0;
        if (!va_to_pa(kaddr + done, &pa)) {
            return false;
        }
        size_t n = len - done;
        if (n > 0x1000) {
            n = 0x1000;
        }
        if (!physrw_write(pa, src + done, n)) {
            return false;
        }
        done += n;
    }
    return true;
}

static const struct krw_backend g_be = {
    .name = "socket-pev1",
    .kread = be_kread,
    .kwrite = be_kwrite,
};

static int plat_init(void)
{
    if (!physrw_begin()) {
        KERR("后端：物理层启动失败");
        return -1;
    }
    pmap_set_reader(physrw_kread);
    pmap_set_granule(14);
    if (!pf_derive()) {
        KERR("后端：patchfinder 失败");
        return -2;
    }
    return 0;
}

static void plat_deinit(void)
{
    physrw_end();
}

static const struct krw_backend *plat_backend(void)
{
    return &g_be;
}

static const kfw_platform_t g_plat = {
    .name = "socket-pev1/ios17",
    .init = plat_init,
    .deinit = plat_deinit,
    .backend = plat_backend,
};

const kfw_platform_t *kfw_default_platform(void)
{
    return &g_plat;
}