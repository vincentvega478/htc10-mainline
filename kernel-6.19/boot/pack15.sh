#!/bin/bash
# "Main 1": image for the main start area (p59). Kernel, hardware description and drivers are taken byte for byte from the test 14 base image; only start scripts differ. No secrets: the phone adds those.
set -e; cd ~/htc10-linux/mainline; IN=../images/linux-619-test14-base.img; OUT=../images/linux-619-main1-base.img; R=../src/rd15
rm -rf $R; mkdir $R; python3 -I - $IN <<'P'
import sys,struct
b=open(sys.argv[1],'rb').read(); k,_,r=struct.unpack('<3I',b[8:20]); o=4096+(k+4095)//4096*4096
open('k15','wb').write(b[4096:4096+k]); open('r14.gz','wb').write(b[o:o+r])
P
(cd $R && gzip -dc ../../mainline/r14.gz | cpio -idm --quiet --no-absolute-filenames 2>/dev/null)
B=$R/usr/local/bin; install -m 755 init15 $R/init; install -m 755 nura-boot15 $B/nura-boot; install -m 755 tailscale-run15 $B/tailscale-run
(cd $R && find . | LC_ALL=C sort | cpio -o -H newc -R 0:0 2>/dev/null | gzip -9n) > ramdisk15.gz
python3 -I - $IN k15 ramdisk15.gz $OUT <<'P'
import sys,struct
ref,kern,rd,out=sys.argv[1:5]; h=bytearray(open(ref,'rb').read(4096)); K=open(kern,'rb').read(); R=open(rd,'rb').read(); pg=4096
c=h[64:576].rstrip(b'\0'); n=c.replace(b' initcall_debug',b''); assert len(n)<len(c); h[64:576]=n.ljust(512,b'\0'); struct.pack_into('<I',h,16,len(R))
pad=lambda b:b+b'\0'*(-len(b)%pg); open(out,'wb').write(bytes(h)+pad(K)+pad(R)); re=0x82200000+len(R)
print('image',4096+len(pad(K))+len(pad(R)),'start-up files end 0x%x'%re,'OK' if re<0x83400000 else 'TOO BIG'); print(n.decode())
P
rm -f r14.gz; sha256sum $OUT
