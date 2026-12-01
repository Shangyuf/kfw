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
2. 把 `app/*.m` 编成壳 App 的目标文件
3. 链接成 `kfwshell.app/kfwshell`，依赖 UIKit / Foundation / IOKit
4. `ldid -S` 做 ad-hoc 签名（没装 ldid 则跳过，签名由装机方处理）
5. 用 `tools/repack.py` 把 `Payload/` 打成 `out.ipa`

## 需要注意

- 不要改 `tools/build.sh` 里的 `-Wl,-undefined,dynamic_lookup`
- 编译使用 C99 + Objective-C ARC + blocks，不需要 CocoaPods、不需要 .xcodeproj
- 目标最低 iOS 15.0，架构仅 arm64
- 如果签名失败，直接给我 unsigned 的 `out.ipa`，装机方可自己签

## 交付

只要 `out.ipa` 一个文件。
