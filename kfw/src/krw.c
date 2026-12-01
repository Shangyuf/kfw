#include "krw.h"
#include "klog.h"

#include <string.h>

static const struct krw_backend *g_be;

int krw_install(const struct krw_backend *be)
{
    if (!be || !be->kread || !be->kwrite) {
        KERR("krw: 后端不完整");
        return -1;
    }
    if (g_be) {
        KERR("krw: 后端已存在 (%s)", g_be->name ? g_be->name : "?");
        return -2;
    }
    g_be = be;
    KOK("krw: 后端装载 %s", be->name ? be->name : "?");
    return 0;
}

bool krw_ready(void)
{
    return g_be != NULL;
}

const char *krw_backend_name(void)
{
    return g_be && g_be->name ? g_be->name : "(none)";
}

/* ---- 字节读写：越界与地址合法性统一在这里挡 ---- */

static bool rng_ok(uint64_t a, size_t n)
{
    /* 内核 VA 有效区间：0xffffff8000000000 - 0xffffffffffffffff */
    if (a < 0xffffff8000000000ULL) {
        return false;
    }
    uint64_t end = a + n;
    if (end < a) {
        return false; /* 回绕 */
    }
    return true;
}

bool kread_buf(uint64_t kaddr, void *buf, size_t len)
{
    if (!g_be || !buf || !len) {
        return false;
    }
    if (!rng_ok(kaddr, len)) {
        KERR("kread: 地址不合法 %#llx len=%zu", (unsigned long long)kaddr, len);
        return false;
    }
    return g_be->kread(kaddr, buf, len);
}

bool kwrite_buf(uint64_t kaddr, const void *buf, size_t len)
{
    if (!g_be || !buf || !len) {
        return false;
    }
    if (!rng_ok(kaddr, len)) {
        KERR("kwrite: 地址不合法 %#llx len=%zu", (unsigned long long)kaddr, len);
        return false;
    }
    return g_be->kwrite(kaddr, buf, len);
}

/*
 * 窄读窄写统一按 8 字节对齐读整块再移位。
 * 跨 8 字节边界的读会取两次，不假设后端支持非对齐访问。
 */

uint8_t kread8(uint64_t a)
{
    uint64_t v = 0;
    int sh = (int)(a & 7) * 8;
    if (!kread_buf(a & ~7ULL, &v, 8)) {
        return 0;
    }
    return (uint8_t)(v >> sh);
}

uint16_t kread16(uint64_t a)
{
    return (uint16_t)((uint32_t)kread8(a) | ((uint32_t)kread8(a + 1) << 8));
}

uint32_t kread32(uint64_t a)
{
    if ((a & 7) == 0) {
        uint64_t v = 0;
        if (!kread_buf(a, &v, 8)) {
            return 0;
        }
        return (uint32_t)v;
    }
    return (uint32_t)kread8(a)
         | ((uint32_t)kread8(a + 1) << 8)
         | ((uint32_t)kread8(a + 2) << 16)
         | ((uint32_t)kread8(a + 3) << 24);
}

uint64_t kread64(uint64_t a)
{
    if ((a & 7) == 0) {
        uint64_t v = 0;
        if (!kread_buf(a, &v, 8)) {
            return 0;
        }
        return v;
    }
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= (uint64_t)kread8(a + (uint64_t)i) << (i * 8);
    }
    return v;
}

uint64_t kreadptr(uint64_t a)
{
    uint64_t p = kread64(a);
    /* PAC 剥离：内核指针有效位只到 48，高位是签名 */
    if ((p >> 48) != 0 && ((p >> 48) & 0xffff) != 0xffff) {
        p &= 0x0000ffffffffffffULL;
    }
    return p;
}

void kwrite8(uint64_t a, uint8_t v)
{
    uint64_t cur = 0;
    int sh = (int)(a & 7) * 8;
    if (!kread_buf(a & ~7ULL, &cur, 8)) {
        return;
    }
    cur = (cur & ~(0xffULL << sh)) | ((uint64_t)v << sh);
    kwrite_buf(a & ~7ULL, &cur, 8);
}

void kwrite16(uint64_t a, uint16_t v)
{
    kwrite8(a, (uint8_t)(v & 0xff));
    kwrite8(a + 1, (uint8_t)(v >> 8));
}

void kwrite32(uint64_t a, uint32_t v)
{
    if ((a & 7) == 0) {
        uint64_t cur = 0;
        if (!kread_buf(a, &cur, 8)) {
            return;
        }
        cur = (cur & 0xffffffff00000000ULL) | (uint64_t)v;
        kwrite_buf(a, &cur, 8);
        return;
    }
    for (int i = 0; i < 4; i++) {
        kwrite8(a + (uint64_t)i, (uint8_t)(v >> (i * 8)));
    }
}

void kwrite64(uint64_t a, uint64_t v)
{
    if ((a & 7) == 0) {
        kwrite_buf(a, &v, 8);
        return;
    }
    for (int i = 0; i < 8; i++) {
        kwrite8(a + (uint64_t)i, (uint8_t)(v >> (i * 8)));
    }
}

void kwriteptr(uint64_t a, uint64_t v)
{
    kwrite64(a, v & 0x0000ffffffffffffULL);
}