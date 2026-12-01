# 交接：kfw 内核读写 App

重装 Operit 后先读这份，读完再接活。

## 是什么

未越狱 iOS 的内核读写框架 + 壳 App（kfwshell，com.kfw.shell）。漏洞本体是 opa334/darksword-kexploit 的 vendor 副本，壳与上层（提权、注入、偏移校准）是自己的。设备 iPhone 15 Pro Max / iOS 17.6.1 / arm64e。

## 当前状态

能编译、能装、能启动，内核未拿到。

卡点：socket 竞态没建立。物理页释放了，但 socket PCB 从不落进被释放的页，扫描读不到 PCB（日志：gencnt 没找到 / Found freed PCB Page!）。

## 已解决，别再踩

- sys/fileport.h 私有头缺失 → kfw/vendor/sys/fileport.h
- __isPlatformVersionAtLeast 缺失导致启动即 abort → kfw/vendor/ds_avail.m
- 双实例抢 socket → kfw_start 互斥，构造函数不再自动起
- 日志乱码 / NSLog 自激 → kfw/vendor/ds_logpipe.m 直写 LogStore，UTF-8
- 重映射失败即 exit 导致闪退 → 改成跳过本轮
- inp_gencnt 写死 0x78 不对 → 按值域扫 + 内核指针三重判据
- 搜索映射 1GB → 256MB，降低 jetsam
- socket 常驻不释放（fast 模式）

## 下一步

顺序改成：先释放 pc 页 → 再喷 socket → 再扫。现在“先喷再扫”，页在扫描时才释放，PCB 赶不上。

## 参考实现

用户手上有能跑通的同类 App（心友2.zip，主二进制 EasyNotepad，未去符号，13179 个符号）。关键符号：_preflight_socket_spray_fast、_spray_socket_fast、_active_socket_port、_sockets_release_fast、_find_and_corrupt_socket、_init_process_markers。代码 MBA 混淆，需反汇编读。

## 环境坑

Operit 的 ARM64 终端会 fd 耗尽（Too many open files），重启与新建配置都治不好。反汇编先把 kfw App 从多任务划掉。反汇编脚本 kdis.py（lief + capstone）在产出目录，可能随重装丢失，需重写。

## 构建

不靠本地。推 main 自动跑 GitHub Actions（ubuntu + theos SDK），产物在 dist/out.ipa，日志在 ci-build.log。

触发：POST /repos/Shangyuf/kfw/actions/workflows/build.yml/dispatches  {ref: main}

产物未签名，装机需自己签。

## 写作约定

用户要短句、直接、不要免责声明、不要当外行解释。改完说改了什么、看什么证据。