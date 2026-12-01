#ifndef PRIV_H
#define PRIV_H

#include <stdint.h>
#include <stdbool.h>

/* 提权三步：ucred 置根、沙盒槽清空、AMFI 放行 */
bool priv_root(void);
bool priv_unsandbox(void);
bool priv_task_for_pid(void);

const char *priv_last_error(void);

#endif /* PRIV_H */