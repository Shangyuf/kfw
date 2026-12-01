#!/bin/bash
# Linux（Ubuntu runner）上交叉编译 iOS arm64 → IPA
# 需要: clang, lld, unzip, iPhoneOS SDK
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_NAME="${1:-out}"
SDK_ROOT="${SDK_ROOT:-$ROOT/sdk}"
THEOS_SDKS="${THEOS_SDKS:-}"

# 找 SDK：按版本号排序取最新
SDK=$(ls -d "$SDK_ROOT"/*/iPhoneOS*.sdk "$SDK_ROOT"/iPhoneOS*.sdk \
             "$THEOS_SDKS"/*/iPhoneOS*.sdk "$THEOS_SDKS"/iPhoneOS*.sdk 2>/dev/null \
      | sort -V | tail -1 || true)
if [ -z "$SDK" ]; then
    echo "找不到 iPhoneOS SDK" >&2
    exit 1
fi
echo "SDK: $SDK"

TARGET="-target arm64-apple-ios15.0"
COMMON="$TARGET -isysroot $SDK -O2 -g -fblocks -Wno-everything"
WORK="$ROOT/build"
rm -rf "$WORK"; mkdir -p "$WORK"

OBJS=()
for f in "$ROOT"/kfw/src/*.c; do
    o="$WORK/kfw_$(basename "${f%.c}").o"
    clang $COMMON -fPIC -I"$ROOT/kfw/include" -c "$f" -o "$o"
    OBJS+=("$o")
done

# 内核利用本体（ObjC，不开 ARC）
for f in "$ROOT"/kfw/vendor/*.m; do
    o="$WORK/ds_$(basename "${f%.m}").o"
    clang $COMMON -fno-objc-arc -I"$ROOT/kfw/vendor" -c "$f" -o "$o"
    OBJS+=("$o")
done

APP="$WORK/Payload/kfwshell.app"
mkdir -p "$APP"
cp -R "$ROOT"/host/kfwshell/. "$APP/"
BIN="$APP/kfwshell"

for f in "$ROOT"/app/*.m; do
    o="$WORK/app_$(basename "${f%.m}").o"
    clang $COMMON -fobjc-arc -I"$ROOT/app" -I"$ROOT/kfw/include" -c "$f" -o "$o"
    OBJS+=("$o")
done

clang $COMMON -fuse-ld=lld -o "$BIN" "${OBJS[@]}" \
    -framework UIKit -framework Foundation -framework IOKit -framework IOSurface \
    -Wl,-undefined,dynamic_lookup

# 链接后自检：ds_* 必须已定义，不能靠 dynamic_lookup 蒙混过去
NM=$(command -v llvm-nm || command -v nm || true)
for sym in ds_run ds_kernel_base ds_kread_buf ds_kwrite_buf kfw_start; do
    if [ -n "$NM" ] && ! $NM -g "$BIN" 2>/dev/null | grep -q "$sym\$"; then
        echo "链接后缺符号: $sym（vendor 没编进来？）" >&2
        exit 1
    fi
done

if command -v ldid >/dev/null 2>&1; then
    ldid -S "$BIN" || true
fi

python3 "$ROOT/tools/repack.py" "$WORK/Payload" "$ROOT/$OUT_NAME.ipa"
echo "产物: $ROOT/$OUT_NAME.ipa"
ls -la "$ROOT/$OUT_NAME.ipa"