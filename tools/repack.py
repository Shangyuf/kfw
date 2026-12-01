#!/usr/bin/env python3
"""把 Payload 目录压回 ipa。"""
import os, sys, zipfile


def main():
    if len(sys.argv) < 3:
        print("用法: repack.py <Payload 目录> <输出.ipa>")
        return 1
    root, out = sys.argv[1], sys.argv[2]

    if os.path.exists(out):
        os.remove(out)

    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
        for base, dirs, files in os.walk(root):
            arc_base = os.path.relpath(base, os.path.dirname(root))
            z.write(base, arc_base)
            for f in files:
                p = os.path.join(base, f)
                z.write(p, os.path.join(arc_base, f))
    print("已生成 %s" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())