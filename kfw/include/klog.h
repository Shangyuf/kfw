#ifndef KLOG_H
#define KLOG_H

#include <stdio.h>
#include <stdbool.h>

int  klog_open(const char *path);   /* NULL -> $HOME/Documents/kfw.log */
void klog_close(void);

void klog_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define KDBG(fmt, ...) klog_printf("[d] " fmt, ##__VA_ARGS__)
#define KINF(fmt, ...) klog_printf("[*] " fmt, ##__VA_ARGS__)
#define KOK(fmt, ...)  klog_printf("[+] " fmt, ##__VA_ARGS__)
#define KERR(fmt, ...) klog_printf("[!] " fmt, ##__VA_ARGS__)

#endif /* KLOG_H */