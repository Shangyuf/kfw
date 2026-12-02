# kfw 进度（交接）

## 现在到哪了

kfw 跑到了 **Found control_socket**，控制 socket 已拿到（`[+] Found control_socket at idx: NNN`）。
卡在下一步：`krw_sockets_leak_forever()` 里所有 `early_kread` 返回 0，于是报
`Couldn't find controlSocketAddr || rwSocketAddr`。

## 已照抄进 kfw/vendor/ds_exploit.m 的（对齐心友 App，均有日志/反汇编证据）

1. 搜索映射恢复 1GB：`totalSearchMappingPagesNum = 0x1000 * 0x10`（心友日志 `0x10000`、`searchMappingNum: 0x8`）
2. preflight 预热：先喷 22528 个 socket 再全放（心友 `_preflight_socket_spray_fast` 内部就是 spray→release）
3. `spray_socket` 里每个 socket 建好后立刻
   `setsockopt(fd, IPPROTO_ICMPV6=58, ICMP6_FILTER=18, 32字节零缓冲, 32)`
   （心友 `0x1002507b0` 处：w1=0x3a, w2=0x12, w4=0x20, bl _setsockopt）
4. 命中判定改为：`gencnt（cand+0x78）落在本次 spray 区间` 就算命中（icmp6 字段实测是 0xffffffffffff，不是指针）

## 还没解决的一条（下一步就干这个）

`set_target_kaddr` 只对 controlSocket 做 setsockopt，而 `early_kread` 是对 rwSocket 做 getsockopt，
读出来全是 0。**不要凭猜改**，先读心友的实现：

- `_set_target_kaddr = 0x100250584`（已确认：函数内只有一处 setsockopt，fd 来自全局 `0x100749000+824`）
- `_early_kread      = 0x1002571ec`
- `_find_and_corrupt_socket = 0x100258bb8`
- `_spray_socket_fast = 0x100288430`
- `_preflight_socket_spray_fast = 0x100287e60`
- `_sockets_release_fast = 0x100245838`
- `_off_inpcb_inp_socket = 0x10827ca38`（__common，运行时赋值）
- `_off_socket_so_proto = 0x10827ca4c`，`_off_socket_so_usecount = 0x10827ca48`

局部补丁（未验证，只加了一处）：`setTargetKaddr` 里同时对 rwSocket 做一次 setsockopt —— 这是推断，未确认，下一步应该用反汇编证实或推翻。

## 反汇编环境（已踩通）

- 终端是 ARM64 容器，`objdump -D -b binary -m aarch64 --adjust-vma=<addr>` 可用（不支持直接读 Mach-O，要先用 dd 切字节）
- 文件偏移 = 0x4000 + (vmaddr - 0x100000000)
- 符号表：symoff 0x8011a0 / nsyms 0x337b / stroff 0x835468（切片内偏移，绝对要 +0x4000）
- `__stubs` = 0x1006c5774，步长 12，起始间接索引 0
- 间接符号表 = 绝对 0x838950 起，0x2c5 条
- 心友二进制：`EasyNotepad`（xinyou_reader.ipa 解出来的 Payload/EasyNotepad.app/EasyNotepad）
- 那版的部分函数是 MBA 混淆（跳转表 + 不透明谓词），线性读没用，要靠常量/调用点定位

## 构建与发布

推 main 触发 GitHub Actions，产物 dist/out.ipa。token 由用户提供，不入库。
