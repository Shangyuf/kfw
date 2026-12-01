#include "kutils.h"
#include "klog.h"

#include <ctype.h>
#include <string.h>

bool kaddr_is_kernel_ptr(uint64_t p)
{
    if (!p) {
        return false;
    }
    uint64_t s = kptr_strip(p);
    return s >= 0xffffff8000000000ULL;
}

uint64_t kptr_strip(uint64_t p)
{
    if ((p >> 48) != 0 && ((p >> 48) & 0xffff) != 0xffff) {
        return p & 0x0000ffffffffffffULL;
    }
    return p;
}

uint64_t kptr_sign_bits(uint64_t p)
{
    return p & 0xffff000000000000ULL;
}

void kdump_buf(const char *tag, uint64_t addr, const void *buf, size_t len)
{
    const uint8_t *b = (const uint8_t *)buf;
    char line[128];
    size_t i, j;

    KINF("%s @ %#llx (%zu bytes)", tag, (unsigned long long)addr, len);
    for (i = 0; i < len; i += 16) {
        size_t n = (len - i > 16) ? 16 : (len - i);
        int off = snprintf(line, sizeof(line), "  %04zx  ", i);
        for (j = 0; j < 16; j++) {
            if (j < n) {
                off += snprintf(line + off, sizeof(line) - (size_t)off, "%02x ", b[i + j]);
            } else {
                off += snprintf(line + off, sizeof(line) - (size_t)off, "   ");
            }
        }
        off += snprintf(line + off, sizeof(line) - (size_t)off, " |");
        for (j = 0; j < n; j++) {
            uint8_t c = b[i + j];
            line[off++] = (char)(isprint(c) ? c : '.');
            if (off >= (int)sizeof(line) - 2) {
                break;
            }
        }
        line[off++] = '|';
        line[off] = 0;
        KINF("%s", line);
    }
}

void khexdump(uint64_t addr, size_t len)
{
    uint8_t buf[256];
    size_t done = 0;

    while (done < len) {
        size_t n = (len - done > sizeof(buf)) ? sizeof(buf) : (len - done);
        if (!kread_buf(addr + done, buf, n)) {
            KERR("khexdump 读失败 @ %#llx", (unsigned long long)(addr + done));
            return;
        }
        kdump_buf("", addr + done, buf, n);
        done += n;
    }
}

/* ---- 结构内字段发现 ---- */

uint32_t kfind_u32(uint64_t base, uint32_t lo, uint32_t hi, uint32_t want, uint32_t step)
{
    for (uint32_t off = lo; off < hi; off += step) {
        if (kread32(base + off) == want) {
            return off;
        }
    }
    return 0;
}

uint32_t kfind_kptr(uint64_t base, uint32_t lo, uint32_t hi, uint32_t step)
{
    for (uint32_t off = lo; off < hi; off += step) {
        uint64_t p = kreadptr(base + off);
        if (kaddr_is_kernel_ptr(p)) {
            return off;
        }
    }
    return 0;
}

uint32_t kfind_backref(uint64_t base, uint32_t lo, uint32_t hi, uint32_t step, uint64_t want)
{
    for (uint32_t off = lo; off < hi; off += step) {
        uint64_t p = kreadptr(base + off);
        if (p != want) {
            continue;
        }
        /* 去掉自身地址参与比较的自引用字段 */
        if (base + off == want) {
            continue;
        }
        return off;
    }
    return 0;
}

/* ---- 进程链表 ---- */

int kproc_walk(kproc_cb cb, void *ctx)
{
    uint64_t head = g_off.kernproc;
    uint64_t p;
    int n = 0;

    if (!head) {
        KERR("kproc_walk: kernproc 未校准");
        return -1;
    }

    p = head;
    for (int guard = 0; guard < 4096; guard++) {
        int rc = cb(p, ctx);
        if (rc) {
            return rc;
        }
        n++;

        p = kreadptr(p + g_off.proc_p_list_next);
        if (!p) {
            break;
        }
        if (p == head) {
            break; /* 环形链表回到头 */
        }
        if (!kaddr_is_kernel_ptr(p)) {
            KERR("kproc_walk: 链表断裂于 %#llx", (unsigned long long)p);
            break;
        }
    }
    return n;
}

int kproc_pid(uint64_t proc)
{
    return (int)kread32(proc + g_off.proc_p_pid);
}

bool kproc_comm(uint64_t proc, char *out, size_t cap)
{
    if (!out || !cap) {
        return false;
    }
    memset(out, 0, cap);
    return kread_buf(proc + g_off.proc_p_comm, out, cap - 1);
}

uint64_t kproc_task(uint64_t proc)
{
    return kreadptr(proc + g_off.proc_p_task);
}

struct find_ctx {
    int         pid;
    const char *comm;
    uint64_t    hit;
};

static int find_cb(uint64_t proc, void *ctxp)
{
    struct find_ctx *c = (struct find_ctx *)ctxp;

    if (c->pid >= 0 && kproc_pid(proc) == c->pid) {
        c->hit = proc;
        return 1;
    }
    if (c->comm) {
        char comm[32];
        if (kproc_comm(proc, comm, sizeof(comm)) && strcmp(comm, c->comm) == 0) {
            c->hit = proc;
            return 1;
        }
    }
    return 0;
}

uint64_t kproc_by_pid(int pid)
{
    struct find_ctx c = { pid, NULL, 0 };
    kproc_walk(find_cb, &c);
    return c.hit;
}

uint64_t kproc_by_comm(const char *comm)
{
    struct find_ctx c = { -1, comm, 0 };
    kproc_walk(find_cb, &c);
    return c.hit;
}