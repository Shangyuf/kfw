#ifndef _KFW_SYS_FILEPORT_H
#define _KFW_SYS_FILEPORT_H

/* fileport 是私有头，公开 SDK 里没有，这里只补用到的两个符号。 */
#include <mach/mach.h>

typedef mach_port_t fileport_t;

int fileport_makeport(int fd, fileport_t *port_out);
int fileport_makefd(fileport_t port);

#endif
