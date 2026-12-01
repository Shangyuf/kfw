#include "kfw.h"
#include "klog.h"
#include "physrw.h"
#include "pf.h"

#include <dispatch/dispatch.h>
#include <pthread.h>

static int g_start_rc = -100;
static volatile int g_running;
static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;

int kfw_start(void)
{
    pthread_mutex_lock(&g_mtx);
    if (g_start_rc == 0) {
        pthread_mutex_unlock(&g_mtx);
        return 0;
    }
    if (g_running) {
        pthread_mutex_unlock(&g_mtx);
        return -101;
    }
    g_running = 1;
    pthread_mutex_unlock(&g_mtx);

    int rc;
    if (kfw_install_platform(kfw_default_platform()) != 0) {
        rc = -1;
    } else {
        rc = kfw_init();
    }

    pthread_mutex_lock(&g_mtx);
    g_start_rc = rc;
    g_running = 0;
    pthread_mutex_unlock(&g_mtx);
    return rc;
}

int kfw_start_state(void) { return g_start_rc; }

/* dylib 被 dlopen 后自动跑 */
__attribute__((constructor))
static void kfw_ctor(void)
{
    klog_open(NULL);
    KINF("kfw 载入");
    /* 不在启动时自动起漏洞：两个实例抢 socket 会让 spray 不足、
       gencnt 列表错位。统一由用户点「获取 ROOT」触发。 */
}