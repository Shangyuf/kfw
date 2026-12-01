#ifndef RCALL_H
#define RCALL_H

#include <stdint.h>
#include <stdbool.h>

/* 在目标进程里按「dylib 名 + 符号名」解析地址 */
uint64_t rcall_resolve(const char *dylib, const char *sym);

/* 在目标进程里远程执行一次 dlopen(path)，成功返回 true */
bool rcall_inject(const char *dylib_path);

#endif /* RCALL_H */