#ifndef KFW_H
#define KFW_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include "klog.h"
#include "krw.h"
#include "offs.h"
#include "kutils.h"

#define KFW_VERSION "0.1.0"

/*
 * 平台后端：负责把具体漏洞变成一对 kread/kwrite。
 * 第一阶段（未越狱）：physrw 后端 —— 拿物理内存读写 + kva2pa。
 * 第二阶段（已越狱）：tfp0 后端 —— 直接 kread/kwrite。
 * 上层完全不感知差异。
 */
typedef struct kfw_platform {
    const char *name;
    int  (*init)(void);        /* 起漏洞；成功后 g_off.kernel_base / data_base 必须已填 */
    void (*deinit)(void);
    const struct krw_backend *(*backend)(void);
} kfw_platform_t;

int         kfw_install_platform(const kfw_platform_t *plat);
int         kfw_init(void);
void        kfw_deinit(void);
bool        kfw_ready(void);
const char *kfw_last_error(void);

/* 内置后端（socket/pe_v1，iOS 17 分支） */
const kfw_platform_t *kfw_default_platform(void);

/* 一步启动：装内置后端 + 初始化 + 自检，返回 0 表示可用 */
int  kfw_start(void);

#endif /* KFW_H */