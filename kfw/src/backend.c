#include "kfw.h"
#include "klog.h"
#include "krw.h"
#include "offs.h"
#include "../vendor/ds.h"

/*
 * 后端：直接承载 DarkSword 内核利用（opa334 移植版）。
 * ds 自带内核读写与基址，我们的 krw 层只做粒度适配。
 */

int ds_logpipe_start(void);

static bool be_kread(uint64_t kaddr, void *buf, size_t len)
{
    ds_kread_buf(kaddr, buf, len);
    return true;
}

static bool be_kwrite(uint64_t kaddr, const void *buf, size_t len)
{
    ds_kwrite_buf(kaddr, buf, len);
    return true;
}

static const struct krw_backend g_be = {
    .name = "darksword",
    .kread = be_kread,
    .kwrite = be_kwrite,
};

static int plat_init(void)
{
    ds_logpipe_start();

    KINF("起 DarkSword 利用");
    int rc = ds_run();

    uint64_t kb = ds_kernel_base();
    KINF("ds_run 返回 rc=%d kb=%#llx", rc, (unsigned long long)kb);
    if (!kb) {
        KERR("内核基址为空");
        return -1;
    }
    g_off.kernel_base = kb;
    g_off.kernel_slide = kb - 0xfffffff007004000ULL;
    g_off.text_size = 0x2000000;
    g_off.data_base = kb + 0x400000;
    g_off.data_size = 0x1000000;
    KOK("内核基址 %#llx slide %#llx", (unsigned long long)kb,
        (unsigned long long)g_off.kernel_slide);
    return 0;
}

static void plat_deinit(void)
{
}

static const struct krw_backend *plat_backend(void)
{
    return &g_be;
}

static const kfw_platform_t g_plat = {
    .name = "darksword/ios15-26",
    .init = plat_init,
    .deinit = plat_deinit,
    .backend = plat_backend,
};

const kfw_platform_t *kfw_default_platform(void)
{
    return &g_plat;
}
