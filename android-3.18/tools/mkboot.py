# Build an Android boot image (header v0) using the same layout as the reference image.
import sys,struct,hashlib
ref,kernel,ramdisk,out=sys.argv[1:5]
h=bytearray(open(ref,'rb').read(4096)); K=open(kernel,'rb').read(); R=open(ramdisk,'rb').read()
k,ka,r,ra,s,sa,t,p=struct.unpack('<8I',h[8:40]); assert h[:8]==b'ANDROID!' and s==0
struct.pack_into('<I',h,8,len(K)); struct.pack_into('<I',h,16,len(R))
d=hashlib.sha1()
for b in (K,R,b''): d.update(b); d.update(struct.pack('<I',len(b)))
h[576:608]=d.digest().ljust(32,b'\0')
pad=lambda b:b+b'\0'*(-len(b)%p)
img=bytes(h[:p])+pad(K)+pad(R); assert len(img)<=65536*1024,'too big for the recovery partition'
open(out,'wb').write(img); print(out,len(img),'bytes')
