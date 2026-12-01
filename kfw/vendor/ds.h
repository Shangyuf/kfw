#ifndef DS_H
#define DS_H

#include <stdint.h>
#include <stddef.h>

/* DarkSword 内核利用（opa334 移植版，iOS 15–26） */
int      ds_run(void);
uint64_t ds_kernel_base(void);
void     ds_kread_buf(uint64_t where, void *buf, size_t len);
void     ds_kwrite_buf(uint64_t where, const void *buf, size_t len);

#endif
