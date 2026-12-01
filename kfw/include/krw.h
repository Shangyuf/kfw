#ifndef KRW_H
#define KRW_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * 内核读写后端。kaddr 是内核虚拟地址。
 * 后端只负责「这段内核 VA 能不能读/写」，宽窄对齐、PAC、越界防护一律由本层做。
 */
struct krw_backend {
    const char *name;
    bool (*kread)(uint64_t kaddr, void *buf, size_t len);
    bool (*kwrite)(uint64_t kaddr, const void *buf, size_t len);
};

int          krw_install(const struct krw_backend *be);
bool         krw_ready(void);
const char  *krw_backend_name(void);

bool kread_buf(uint64_t kaddr, void *buf, size_t len);
bool kwrite_buf(uint64_t kaddr, const void *buf, size_t len);

uint8_t  kread8(uint64_t a);
uint16_t kread16(uint64_t a);
uint32_t kread32(uint64_t a);
uint64_t kread64(uint64_t a);
uint64_t kreadptr(uint64_t a);

void kwrite8(uint64_t a, uint8_t v);
void kwrite16(uint64_t a, uint16_t v);
void kwrite32(uint64_t a, uint32_t v);
void kwrite64(uint64_t a, uint64_t v);
void kwriteptr(uint64_t a, uint64_t v);

#endif /* KRW_H */