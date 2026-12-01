# kfw 构建说明（给代打包的人看）

## 环境
- macOS + Xcode（任何 14.x/15.x 均可）
- 已安装 `ldid`（可不装，见下）

## 构建

```bash
./tools/build.sh out
```

产物：`out.ipa`（在仓库根目录）

## 脚本做了什么

1. 用 `xcrun -sdk iphoneos clang` 把 `kfw/src/*.c` 编成 arm64 目标文件
2. 把 `kfw/vendor/*.m`（DarkSword 内核利用本体）以 `-fno-objc-arc` 编成目标文件
3. 把 `app/*.m` 编成壳 App 的目标文件（ARC）
4. 链接成 `kfwshell.app/kfwshell`，依赖 UIKit / Foundation / IOKit / IOSurface
5. 链接后用 `nm` 自检 `ds_run / ds_kernel_base / ds_kread_buf / ds_kwrite_buf / kfw_start` 均已定义，缺符号直接失败
6. `ldid -S` 做 ad-hoc 签名（没装 ldid 则跳过，签名由装机方处理）
7. 用 `tools/repack.py` 把 `Payload/` 打成 `out.ipa`

## 需要注意

- 不要改 `tools/build.sh` 里的 `-Wl,-undefined,dynamic_lookup`；正因如此才加了第 5 步的 nm 自检，否则缺符号会在运行时才炸
- `kfw/vendor/*.m` 必须关 ARC（`-fno-objc-arc`），壳和内核层不用 ARC 混编
- 编译使用 C99 + Objective-C ARC + blocks，不需要 CocoaPods、不需要 .xcodeproj
- 目标最低 iOS 15.0，架构仅 arm64
- 如果签名失败，直接给我 unsigned 的 `out.ipa`，装机方可自己签

## 交付

只要 `out.ipa` 一个文件。
