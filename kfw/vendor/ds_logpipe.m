#import <Foundation/Foundation.h>
#include <unistd.h>
#include <stdio.h>
#include <pthread.h>

/* 把 stdout/stderr 接到一个管道，逐行转进 App 日志页。
 * ds_exploit.m 全程 printf，接不上就什么也看不见。 */

void app_log(NSString *fmt, ...);

static int g_r;
static pthread_t g_th;

static void *pump(void *arg)
{
    (void)arg;
    char buf[512];
    char line[600];
    size_t n = 0;
    NSAutoreleasePool *pool = [NSAutoreleasePool new];

    for (;;) {
        ssize_t r = read(g_r, buf, sizeof(buf));
        if (r <= 0) {
            break;
        }
        for (ssize_t i = 0; i < r; i++) {
            char ch = buf[i];
            if (ch == '\n' || n >= sizeof(line) - 1) {
                line[n] = 0;
                if (n) {
                    app_log(@"[ds] %s", line);
                    [pool drain];
                    pool = [NSAutoreleasePool new];
                }
                n = 0;
            } else {
                line[n++] = ch;
            }
        }
    }
    [pool drain];
    return NULL;
}

int ds_logpipe_start(void)
{
    if (g_r) {
        return 0;
    }
    int p[2];
    if (pipe(p) != 0) {
        return -1;
    }
    g_r = p[0];
    dup2(p[1], STDOUT_FILENO);
    dup2(p[1], STDERR_FILENO);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    pthread_create(&g_th, NULL, pump, NULL);
    return 0;
}
