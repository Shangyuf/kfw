#!/usr/bin/env python3
"""给 arm64 Mach-O 注入 LC_LOAD_DYLIB。仅用于重打包自己的副本。"""
import struct, sys

LC_LOAD_DYLIB = 0x0C
LC_SEGMENT_64 = 0x19
LC_SYMTAB = 0x2
LC_DYLD_INFO = 0x22
LC_DYLD_INFO_ONLY = 0x80000022
LC_CODE_SIG = 0x1D
LC_FUNC_STARTS = 0x26
LC_DYLD_CHAINED = 0x80000034
LC_DYLD_EXPORTS = 0x80000033
LC_CHAINED_FIXUPS = 0x32
LC_DATA_IN_CODE = 0x29


def align8(v):
    return (v + 7) & ~7


def main():
    if len(sys.argv) < 3:
        print("用法: inject.py <macho> <dylib_path>")
        return 1
    path, dylib = sys.argv[1], sys.argv[2]

    data = bytearray(open(path, "rb").read())
    magic, cputype, cpusub, filetype, ncmds, sizeofcmds, flags = struct.unpack_from(
        "<IIIIIII", data, 0)
    if magic != 0xFEEDFACF:
        print("不是 64 位 Mach-O")
        return 1
    if cputype & 0xFFFFFF != 12:
        print("不是 arm64")
        return 1

    cmds_end = 32 + sizeofcmds
    min_off = None
    off = 32
    for _ in range(ncmds):
        cmd, sz = struct.unpack_from("<II", data, off)
        if sz < 8:
            print("加载命令异常")
            return 1
        if cmd == LC_SEGMENT_64:
            nsects = struct.unpack_from("<I", data, off + 64)[0]
            so = off + 72
            for _ in range(nsects):
                foff = struct.unpack_from("<I", data, so + 48)[0]
                fsz = struct.unpack_from("<Q", data, so + 40)[0]
                if fsz and foff:
                    min_off = foff if min_off is None else min(min_off, foff)
                so += 80
        off += sz

    name = dylib.encode() + b"\0"
    cmd_size = align8(24 + len(name))
    need = cmd_size

    if min_off is not None and cmds_end + need > min_off:
        delta = align8(cmds_end + need - min_off)
        data[cmds_end:cmds_end] = b"\0" * delta
        # 修正所有文件偏移
        off = 32
        for _ in range(ncmds):
            cmd, sz = struct.unpack_from("<II", data, off)
            if cmd == LC_SEGMENT_64:
                nsects = struct.unpack_from("<I", data, off + 64)[0]
                so = off + 72
                for _ in range(nsects):
                    pos = so + 48
                    v = struct.unpack_from("<I", data, pos)[0]
                    if v >= cmds_end:
                        struct.pack_into("<I", data, pos, v + delta)
                    so += 80
                pos = off + 40
                v = struct.unpack_from("<Q", data, pos)[0]
                if v >= cmds_end:
                    struct.pack_into("<Q", data, pos, v + delta)
            elif cmd in (LC_SYMTAB, LC_DYLD_INFO, LC_DYLD_INFO_ONLY, LC_DYLD_EXPORTS,
                         LC_DYLD_CHAINED, LC_CHAINED_FIXUPS, LC_FUNC_STARTS, LC_DATA_IN_CODE):
                if cmd == LC_SYMTAB:
                    for p in (off + 8, off + 16):
                        v = struct.unpack_from("<I", data, p)[0]
                        if v >= cmds_end:
                            struct.pack_into("<I", data, p, v + delta)
                else:
                    p = off + 8
                    v = struct.unpack_from("<I", data, p)[0]
                    if v >= cmds_end:
                        struct.pack_into("<I", data, p, v + delta)
            elif cmd == LC_CODE_SIG:
                p = off + 8
                v = struct.unpack_from("<I", data, p)[0]
                if v >= cmds_end:
                    struct.pack_into("<I", data, p, v + delta)
            off += sz

    # 写新命令
    newcmd = struct.pack("<IIIIII", LC_LOAD_DYLIB, cmd_size, 24, 2, 0x10000, 0x10000)
    newcmd += name
    newcmd += b"\0" * (cmd_size - len(newcmd))
    data[cmds_end:cmds_end] = newcmd

    struct.pack_into("<II", data, 16, ncmds + 1, sizeofcmds + cmd_size)
    open(path, "wb").write(data)
    print("已注入 %s -> %s" % (dylib, path))
    return 0


if __name__ == "__main__":
    sys.exit(main())