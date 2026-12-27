# touch-taps.py SECONDS: only listens. Fingers the kernel thinks are down now, then every touch: how long, how far it slid (screen points; programs take more than 24 for a swipe)
import glob,os,struct,sys,time,select,fcntl
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDONLY|os.O_NONBLOCK); mx,my=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]
b=bytearray(struct.pack('i',57)+bytes(40)); fcntl.ioctl(f,0x80000000|(len(b)<<16)|0x450a,b); print('fingers down now:',[v for v in struct.unpack('11i',b)[1:] if v>=0] or 'none')
end=time.time()+float(sys.argv[1]); s=0; T={}; n=0
while time.time()<end:
    if not select.select([f],[],[],.5)[0]: continue
    d=os.read(f,24*64)
    for i in range(0,len(d),24):
        a,u,ty,c,v=struct.unpack('qqHHi',d[i:i+24]); t=a+u/1e6
        if ty!=3: continue
        if c==47: s=v
        elif c==57 and v>=0: T[s]=[t,None,None,0,0]
        elif c==57 and s in T: q=T.pop(s); n+=1; print('slot %d: %4.0f ms, slid %3.0f x %3.0f, from %s,%s'%(s,(t-q[0])*1000,q[3],q[4],q[1],q[2]))
        elif c in(53,54) and s in T:
            k=c-52; P=v*(1440/mx if k==1 else 2560/my); q=T[s]
            if q[k] is None: q[k]=round(P)
            q[k+2]=max(q[k+2],abs(P-q[k]))
print(n,'touches; still down:',list(T))
