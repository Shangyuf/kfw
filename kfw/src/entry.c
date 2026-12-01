#include "kfw.h"
#include "klog.h"
#include "physrw.h"
#include "pf.h"

#include <dispatch/dispatch.h>

static int g_start_rc = -100;

int kfw_start(void)
{
    if (g_start_rc == 0) {
        return 0;
    }
    if (kfw_install_platform(kfw_default_platform()) != 0) {
        g_start_rc = -1;
        return g_start_rc;
    }
    g_start_rc = kfw_init();
    return g_start_rc;
}

int kfw_start_state(void) { return g_start_rc; }

/* dylib 被 dlopen 后自动跑 */
__attribute__((constructor))
static void kfw_ctor(void)
{
    klog_open(NULL);
    KINF("kfw 载入");
    /* 不在构造函数里阻塞主线程太久，起独立线程跑 */
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        int rc = kfw_start();
        if (rc == 0) {
            KOK("kfw 可用");
        } else {
            KERR("kfw 启动失败 rc=%d (%s)", rc, kfw_last_error());
        }
    });
}