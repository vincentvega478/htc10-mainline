# checksum of everything outside p63 in a sparse disk image
import os,sys,hashlib
f=os.open(sys.argv[1],os.O_RDONLY); n=os.fstat(f).st_size; A,Z=9469952*512,60358656*512; h=hashlib.sha256(); z=bytes(4096); c=0
for a,b in ((0,A),(Z,n)):
    o=a
    while o<b:
        try: o=os.lseek(f,o,os.SEEK_DATA)
        except OSError: break
        o-=o%4096
        if o>=b: break
        e=min(b,os.lseek(f,o,os.SEEK_HOLE))
        while o<e:
            d=os.pread(f,4096,o)
            if d!=z: h.update(o.to_bytes(8,'big')+d); c+=1
            o+=4096
print(h.hexdigest()[:32],c,'blocks')
