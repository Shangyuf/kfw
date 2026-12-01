#import <Foundation/Foundation.h>
#include <sys/sysctl.h>
#include <stdlib.h>
#include <stdio.h>

/*
 * clang 的 availability 内建 __isPlatformVersionAtLeast 本该由
 * libclang_rt.ios.a 提供。Linux 交叉编译链里没这个静态库，
 * 链接又开着 -Wl,-undefined,dynamic_lookup，结果启动时 dyld 找不到，
 * 报 "symbol not found in flat namespace" 直接 abort。
 * 这里补一个等价实现：按设备当前系统版本判定。
 */

#define KFW_PLATFORM_IOS 2

static void kfw_os_version(unsigned *maj, unsigned *min, unsigned *sub)
{
    char buf[64] = {0};
    size_t len = sizeof(buf);
    *maj = 0; *min = 0; *sub = 0;
    if (sysctlbyname("kern.osproductversion", buf, &len, NULL, 0) != 0) {
        return;
    }
    sscanf(buf, "%u.%u.%u", maj, min, sub);
}

__attribute__((weak))
int32_t __isPlatformVersionAtLeast(uint32_t platform, uint32_t major, uint32_t minor, uint32_t subminor)
{
    unsigned maj = 0, min = 0, sub = 0;

    if (platform != KFW_PLATFORM_IOS) {
        return 1;
    }
    kfw_os_version(&maj, &min, &sub);
    if (maj != major) {
        return maj > major;
    }
    if (min != minor) {
        return min > minor;
    }
    return sub >= subminor;
}

__attribute__((weak))
int32_t __isPlatformOrVariantPlatformVersionAtLeast(uint32_t platform, uint32_t variantPlatform,
                                                    uint32_t major, uint32_t minor, uint32_t subminor)
{
    (void)variantPlatform;
    return __isPlatformVersionAtLeast(platform, major, minor, subminor);
}
