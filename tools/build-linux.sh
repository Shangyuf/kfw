#!/bin/bash
# Linux（Ubuntu runner）上交叉编译 iOS arm64 → IPA
# 需要: clang, lld, unzip, iPhoneOS SDK
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_NAME="${1:-out}"
SDK_ROOT="${SDK_ROOT:-$ROOT/sdk}"
THEOS_SDKS="${THEOS_SDKS:-}"

# 找 SDK
# 找 SDK：取版本号最高的一个
SDK=""
for d in "$SDK_ROOT"/iPhoneOS*.sdk "$SDK_ROOT"/*/iPhoneOS*.sdk \
         "$THEOS_SDKS"/iPhoneOS*.sdk "$THEOS_SDKS"/*/iPhoneOS*.sdk; do
    [ -d "$d" ] || continue
    if [ -z "$SDK" ] || [[ "$d" > "$SDK" ]]; then
        SDK="$d"
    fi
done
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

APP="$WORK/Payload/kfwshell.app"
mkdir -p "$APP"
cp -R "$ROOT/host/kfwshell/" "$APP/"
BIN="$APP/kfwshell"

for f in "$ROOT"/app/*.m; do
    o="$WORK/app_$(basename "${f%.m}").o"
    clang $COMMON -fobjc-arc -I"$ROOT/app" -I"$ROOT/kfw/include" -c "$f" -o "$o"
    OBJS+=("$o")
done

clang $COMMON -fuse-ld=lld -o "$BIN" "${OBJS[@]}" \
    -framework UIKit -framework Foundation -framework IOKit \
    -Wl,-undefined,dynamic_lookup

if command -v ldid >/dev/null 2>&1; then
    ldid -S "$BIN" || true
fi

python3 "$ROOT/tools/repack.py" "$WORK/Payload" "$ROOT/$OUT_NAME.ipa"
echo "产物: $ROOT/$OUT_NAME.ipa"
ls -la "$ROOT/$OUT_NAME.ipa"