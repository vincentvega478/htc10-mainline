# button-time.py N: Settings must be open on its list. N times: open a page, press back; then says how long after lifting the finger the pictures come (ms), and the longest pause between them.
import os,struct,sys,time,glob,fcntl
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]
D=os.open('/sys/kernel/debug/dri/0/debug/core_irq',os.O_RDONLY); idn=int(time.time())%20000+9000
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def cnt():
    s=os.pread(D,8000,0).decode(); i=s.index('[0, 16]'); return int(s[i:].split('count:')[1].split()[0])
def pid(n='gnome-control-c'):
    for d in glob.glob('/proc/[0-9]*'):
        try:
            if open(d+'/comm').read().strip()==n: return d[6:]
        except OSError: pass
def cpu(q):
    try: v=open('/proc/%s/stat'%q).read().rsplit(')',1)[1].split(); return (int(v[11])+int(v[12]))*10
    except OSError: return -1
def tap(name,x,y,wait,q,hold=.07):
    global idn; idn+=1; x=x*MX//1440; y=y*MY//2560; c0=cpu(q); k=cnt()
    ev((3,47,0),(3,57,idn),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y)); time.sleep(hold); ev((3,47,0),(3,57,-1),(1,330,0)); t=time.time(); T=[]; gone=None; n=0
    while time.time()-t<wait:
        v=cnt(); z=(time.time()-t)*1000
        if v!=k: T.append(z); k=v
        n+=1
        if gone is None and n%4==0 and not os.path.exists('/proc/%s/fd'%q): gone=z
        time.sleep(.004)
    g=[(b-a,a) for a,b in zip(T,T[1:])]; m=max(g) if g else (0,0)
    print('%-8s first %4.0f, last %4.0f ms, %2d pictures, longest pause %3.0f (at %.0f)%s, processor %d ms'%(name,T[0] if T else -1,T[-1] if T else -1,len(T),m[0],m[1],'' if gone is None else ', program gone after %.0f'%gone,cpu(q)-c0 if cpu(q)>=0 else -1))
q=pid(); rows=[1300,900,1700,730]
for i in range(int(sys.argv[1])): tap('open',600,rows[i%4],1.6,q); tap('back',80,165,1.3,q)
tap('close',1370,165,2.5,q)
