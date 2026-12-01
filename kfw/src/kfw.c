#include "kfw.h"

static const kfw_platform_t *g_plat;
static bool g_ready;
static char g_err[256];

static void set_err(const char *msg)
{
    snprintf(g_err, sizeof(g_err), "%s", msg);
}

const char *kfw_last_error(void)
{
    return g_err[0] ? g_err : "ok";
}

int kfw_install_platform(const kfw_platform_t *p)
{
    if (!p || !p->init || !p->backend) {
        set_err("platform backend incomplete");
        return -1;
    }
    g_plat = p;
    return 0;
}

int kfw_init(void)
{
    int rc;

    klog_open(NULL);
    KINF("kfw %s 启动", KFW_VERSION);

    if (!g_plat) {
        set_err("no platform backend installed");
        KERR("%s", kfw_last_error());
        return -2;
    }
    KINF("平台: %s", g_plat->name ? g_plat->name : "?");

    rc = g_plat->init();
    if (rc) {
        set_err("exploit failed");
        KERR("平台初始化失败 rc=%d", rc);
        return -3;
    }

    const struct krw_backend *be = g_plat->backend();
    if (!be) {
        set_err("backend null after exploit");
        KERR("%s", kfw_last_error());
        return -4;
    }
    if (krw_install(be)) {
        set_err("krw install failed");
        return -5;
    }
    KOK("krw 就绪: %s", krw_backend_name());

    if (!offs_calibrate()) {
        set_err("offset calibration failed");
        KERR("%s", kfw_last_error());
        return -6;
    }
    offs_dump();

    /* 自检：读 kernproc 的 comm 必须等于 kernel_task */
    char self[24] = {0};
    if (!kproc_comm(g_off.kernproc, self, sizeof(self))) {
        set_err("readback self-test failed");
        return -7;
    }
    KOK("自检 comm=%s", self);

    g_ready = true;
    KOK("kfw 初始化完成");
    return 0;
}

void kfw_deinit(void)
{
    if (g_plat && g_plat->deinit) {
        g_plat->deinit();
    }
    g_ready = false;
    klog_close();
}

bool kfw_ready(void)
{
    return g_ready;
}