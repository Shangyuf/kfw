#!/bin/bash
# 在 macOS（Codemagic / 本地 Xcode）上构建 kfw 壳 App 并打包 IPA
# 用法: ./build.sh [输出名]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_NAME="${1:-kfw_app}"

SDK=$(xcrun --sdk iphoneos --show-sdk-path)
CLANG="xcrun -sdk iphoneos clang"
MIN=15.0
COMMON="-arch arm64 -isysroot $SDK -miphoneos-version-min=$MIN -O2 -g -fblocks"

WORK="$ROOT/build"
rm -rf "$WORK"
mkdir -p "$WORK"

# 1. 编译内核层（静态链进壳 App，不单独出 dylib）
OBJS=()
for f in "$ROOT"/kfw/src/*.c; do
    o="$WORK/kfw_$(basename "${f%.c}").o"
    $CLANG $COMMON -fPIC -I"$ROOT/kfw/include" -c "$f" -o "$o"
    OBJS+=("$o")
done

# 1b. 内核利用本体（DarkSword，ObjC，必须关 ARC）
for f in "$ROOT"/kfw/vendor/*.m; do
    o="$WORK/ds_$(basename "${f%.m}").o"
    $CLANG $COMMON -fno-objc-arc -I"$ROOT/kfw/vendor" -c "$f" -o "$o"
    OBJS+=("$o")
done

# 2. 编译壳
APP="$WORK/Payload/kfwshell.app"
mkdir -p "$APP"
cp -R "$ROOT/host/kfwshell/" "$APP/"
BIN="$APP/kfwshell"

for f in "$ROOT"/app/*.m; do
    o="$WORK/app_$(basename "${f%.m}").o"
    $CLANG $COMMON -fobjc-arc -I"$ROOT/app" -I"$ROOT/kfw/include" -c "$f" -o "$o"
    OBJS+=("$o")
done

$CLANG $COMMON -o "$BIN" "${OBJS[@]}" \
    -framework UIKit -framework Foundation -framework IOKit -framework IOSurface \
    -Wl,-undefined,dynamic_lookup

# 2b. 链接后自检：ds_* 必须已定义，不能靠 dynamic_lookup 蒙混过去
for sym in ds_run ds_kernel_base ds_kread_buf ds_kwrite_buf kfw_start; do
    if ! nm -gU "$BIN" 2>/dev/null | grep -q " _$sym\$"; then
        echo "链接后缺符号: $sym（vendor 没编进来？）" >&2
        exit 1
    fi
done

# 3. 签名占位
if command -v ldid >/dev/null 2>&1; then
    ldid -S "$BIN"
else
    echo "缺少 ldid，跳过签名"
fi

# 4. 打包
python3 "$ROOT/tools/repack.py" "$WORK/Payload" "$ROOT/$OUT_NAME.ipa"
echo "产物: $ROOT/$OUT_NAME.ipa"
ls -la "$ROOT/$OUT_NAME.ipa"