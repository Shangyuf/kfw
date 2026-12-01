#include "klog.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static FILE *g_fp;
static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;
static char g_path[512];

int klog_open(const char *path)
{
    const char *home = getenv("HOME");
    char buf[512];

    if (path) {
        snprintf(buf, sizeof(buf), "%s", path);
    } else if (home) {
        snprintf(buf, sizeof(buf), "%s/Documents/kfw.log", home);
    } else {
        snprintf(buf, sizeof(buf), "/tmp/kfw.log");
    }

    pthread_mutex_lock(&g_mtx);
    if (g_fp) {
        fclose(g_fp);
        g_fp = NULL;
    }
    g_fp = fopen(buf, "a");
    if (g_fp) {
        snprintf(g_path, sizeof(g_path), "%s", buf);
        fprintf(g_fp, "\n==== kfw log open %ld ====\n", (long)time(NULL));
        fflush(g_fp);
    }
    pthread_mutex_unlock(&g_mtx);

    return g_fp ? 0 : -1;
}

void klog_close(void)
{
    pthread_mutex_lock(&g_mtx);
    if (g_fp) {
        fprintf(g_fp, "==== kfw log close ====\n");
        fclose(g_fp);
        g_fp = NULL;
    }
    pthread_mutex_unlock(&g_mtx);
}

void klog_printf(const char *fmt, ...)
{
    char line[1024];
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(line, sizeof(line) - 2, fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    if (n > (int)sizeof(line) - 2) {
        n = (int)sizeof(line) - 2;
    }
    line[n++] = '\n';
    line[n] = 0;

    pthread_mutex_lock(&g_mtx);
    fwrite(line, 1, (size_t)n, stderr);
    fflush(stderr);
    if (g_fp) {
        fwrite(line, 1, (size_t)n, g_fp);
        fflush(g_fp);
    }
    pthread_mutex_unlock(&g_mtx);
}