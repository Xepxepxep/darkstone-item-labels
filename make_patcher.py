"""Builds patcher/DarkstoneLabels.ps1 from labels.c. The result holds only our own code plus hashes of the game functions it relies on."""
import subprocess,struct,sys,hashlib,base64,os,re
SRC=sys.argv[1]; OUT=sys.argv[2]
def build(base):
    open('tmp.ld','w').write(open('link.ld').read().replace('0xC5E000',hex(base)))
    subprocess.check_call([sys.executable,'-m','ziglang','cc','-target','x86-freestanding-none','-mcpu=pentium','-O2','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-sanitize=all','-fno-pic','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-Wall','-nostdlib','-static','-T','tmp.ld','-Wl,--no-gc-sections','-Wl,-e,0','-o','tmp.elf','labels.c'])
    e=open('tmp.elf','rb').read(); phoff,shoff=struct.unpack_from('<II',e,28); phn,=struct.unpack_from('<H',e,44); shn,=struct.unpack_from('<H',e,48)
    blob=bytearray(); vs=0
    for i in range(phn):
        t,o,va,pa,fs,ms=struct.unpack_from('<6I',e,phoff+32*i)
        if t==1 and ms:
            assert va>=base; end=va-base+fs; blob+=bytes(max(0,end-len(blob))); blob[va-base:end]=e[o:o+fs]; vs=max(vs,va-base+ms)
    sh=[struct.unpack_from('<10I',e,shoff+40*i) for i in range(shn)]; sym={}
    for s in sh:
        if s[1]==2:
            st=sh[s[6]]
            for o in range(s[4],s[4]+s[5],16):
                nm,v=struct.unpack_from('<II',e,o); q=st[4]+nm; nmz=e[q:e.index(b'\0',q)].decode()
                if nmz.startswith('hook_'): sym[nmz]=v-base
    os.remove('tmp.ld'); os.remove('tmp.elf'); return bytes(blob),vs,sym
B=0xC5E000; D=0x01230000
a,vs,sym=build(B); b,vs2,sym2=build(B+D); assert (len(a),vs,sym)==(len(b),vs2,sym2)
absr,relr=[],[]; i=0                                   # dwords that move with the section / that point back into the game
while i<len(a):
    if a[i]==b[i]: i+=1; continue
    for s in range(i,i-4,-1):
        x,=struct.unpack_from('<I',a,s); y,=struct.unpack_from('<I',b,s); d=(y-x)&0xffffffff
        if d==D: absr.append(s); break
        if d==(-D)&0xffffffff: relr.append(s); break
    else: raise SystemExit('relocation? '+hex(i))
    i=s+4
def reloc(bl,d):
    r=bytearray(bl)
    for s in absr: struct.pack_into('<I',r,s,(struct.unpack_from('<I',r,s)[0]+d)&0xffffffff)
    for s in relr: struct.pack_into('<I',r,s,(struct.unpack_from('<I',r,s)[0]-d)&0xffffffff)
    return bytes(r)
assert reloc(a,D)==b
c=a.rstrip(b'\0'); g=open(SRC,'rb').read(); assert hashlib.sha256(g).hexdigest().upper().startswith('9337D8C90F4AFD7D')
funcs=sorted({int(x,16) for x in re.findall(r'FN\(\w+,(0x[0-9a-f]+)\)',open('labels.c').read())})
hsh=lambda va:hashlib.sha256(g[va-0x400000:va-0x400000+32]).hexdigest()[:16]
rel=lambda va,t:b'\xe8'+struct.pack('<i',t-va-5)
sites=[(0x420104,rel(0x420104,0x4253d0),'hook_hud'),(0x42022b,rel(0x42022b,0x41ca20),'hook_pick'),(0x418442,b'\xff\x15\x2c\x04\x51\x00','hook_defwnd')]
for va,o,_ in sites: assert g[va-0x400000:va-0x400000+len(o)]==o
t=open('patcher_template.ps1').read()
wrap=lambda s:"'"+"'+\n  '".join(s[i:i+110] for i in range(0,len(s),110))+"'"
for k,v in {'@BLOB@':wrap(base64.b64encode(c).decode()),'@SIZEOFS@':str(sym['hook_textsize']),'@RAWLEN@':str(len(a)),'@VSIZE@':str(vs),'@BASE@':hex(B),
  '@ABS@':','.join(map(str,absr)),'@REL@':','.join(map(str,relr)),
  '@FUNCS@':"\n".join("  '%x'='%s'"%(f,hsh(f)) for f in funcs),
  '@SITES@':",\n".join("  @{va=0x%x; old='%s'; to=%d}"%(va,o.hex(),sym[s]) for va,o,s in sites)}.items(): t=t.replace(k,v)
open(OUT,'w',newline='\r\n').write(t); print('code',len(c),'abs',len(absr),'rel',len(relr),'funcs',len(funcs),{k:hex(sym[k]) for k in('hook_hud','hook_pick','hook_defwnd')})
