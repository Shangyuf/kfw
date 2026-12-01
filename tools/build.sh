#!/bin/bash
# 在 macOS（Codemagic）上构建 kfw 壳 App 并打包 IPA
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
    -framework UIKit -framework Foundation -framework IOKit \
    -Wl,-undefined,dynamic_lookup

# 3. 签名占位
if command -v ldid >/dev/null 2>&1; then
    ldid -S "$BIN"
else
    echo "缺少 ldid，跳过签名"
fi

# 4. 打包
python3 "$ROOT/tools/repack.py" "$WORK/Payload" "$ROOT/$OUT_NAME.ipa"
echo "产物: $ROOT/$OUT_NAME.ipa"