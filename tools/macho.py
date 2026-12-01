import struct,sys
LC={2:'SYMTAB',5:'SEGMENT',0x19:'SEGMENT_64',0xb:'DYSYMTAB',0xc:'LOAD_DYLIB',0xd:'ID_DYLIB',0xe:'LOAD_DYLINKER',0x1b:'UUID',0x1d:'CODE_SIGNATURE',0x22:'DYLD_INFO',0x80000022:'DYLD_INFO_ONLY',0x2a:'SOURCE_VERSION',0x29:'BUILD_VERSION',0x26:'FUNCTION_STARTS',0x1e:'SEGMENT_SPLIT_INFO',0x32:'CHAINED_FIXUPS',0x80000033:'EXPORTS_TRIE',0x80000034:'DYLD_CHAINED_FIXUPS',0x21:'ENCRYPTION_INFO_64',0x24:'VERSION_MIN_MACOSX',0x25:'VERSION_MIN_IPHONEOS',0x80000028:'MAIN',0x13:'DYLIB_LOAD',0x1c:'DYLIB'}
p=sys.argv[1];d=open(p,'rb').read()
magic,ct,cputype,cpusub,ft,ncmds,szcmds,flags=struct.unpack_from('<IIIIIIII',d,0)
print('magic',hex(magic),'filetype',ft,'ncmds',ncmds,'flags',hex(flags))
o=32
for i in range(ncmds):
  cmd,sz=struct.unpack_from('<II',d,o)
  n=LC.get(cmd,'0x%x'%cmd)
  body=d[o+8:o+sz]
  if cmd in (0x19,5):
    name=body[:16].rstrip(b'\0').decode()
    vmaddr,vmsize,fo,fs=struct.unpack_from('<QQQQ',body,16)
    print(f'[{i}] {n} {name} vm={hex(vmaddr)} fo={hex(fo)} fs={hex(fs)}')
  elif cmd in (0xc,0xd,0x18,0x1f,0x20,0x8000001f):
    off=struct.unpack_from('<I',body,0)[0] if cmd!=0xd else 8
    nm=body[off:].split(b'\0')[0].decode(errors='replace')
    print(f'[{i}] {n} {nm}')
  elif cmd==0x2a: pass
  elif cmd==0x26: print(f'[{i}] FUNCTION_STARTS off={hex(struct.unpack_from("<I",body,0)[0])} size={hex(struct.unpack_from("<I",body,4)[0])}')
  elif cmd in (0x22,0x80000022):
    a=struct.unpack_from('<IIIIIIIIII',body,0); print(f'[{i}] DYLD_INFO rebao={hex(a[0])} rebsz={hex(a[1])} binda={hex(a[2])} bindsz={hex(a[3])} lazyma={hex(a[8])} lazysz={hex(a[9])}')
  elif cmd in (0x1e,0x1d,0x32,0x80000033,0x80000034,0x29,0x1b,0x21):
    print(f'[{i}] {n} data={body[:24].hex()}')
  else: print(f'[{i}] {n} sz={sz}')
  o+=sz
