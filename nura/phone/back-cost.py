# back-cost.py N: Settings open on its list. N times open Apps and go back; for the back animation: pictures per second, longest pause, and what Settings' main thread did (works / waits for the graphics chip / waits for its turn)
import os,struct,sys,time,glob,fcntl,collections
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]; D=os.open('/sys/kernel/debug/dri/0/debug/core_irq',os.O_RDONLY)
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def cnt():
    s=os.pread(D,8000,0).decode(); i=s.index('[0, 16]'); return int(s[i:].split('count:')[1].split()[0])
n=int(time.time())%20000+42000
def tap(x,y):
    global n; n+=1; x=x*MX//1440; y=y*MY//2560; ev((3,47,0),(3,57,n),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y)); time.sleep(.07); ev((3,47,0),(3,57,-1),(1,330,0))
q=[d for d in glob.glob('/proc/[0-9]*') if os.path.exists(d+'/comm') and open(d+'/comm').read().strip()=='gnome-control-c'][-1]; st=os.open(q+'/stat',os.O_RDONLY); wc=os.open(q+'/wchan',os.O_RDONLY)
C=collections.Counter(); T=[]; R=[]
tap(600,1300); time.sleep(1.5); tap(80,165); time.sleep(.9)
for i in range(int(sys.argv[1])):
    tap(600,1300); time.sleep(1.1); tap(80,165); t=time.time(); k=cnt(); P=[0]
    while time.time()-t<.36:
        s=os.pread(st,400,0).decode().rsplit(')',1)[1].split()[0]; w='works' if s=='R' else os.pread(wc,60,0).decode(); C['works' if w in('works','0') else 'chip' if 'fence' in w else 'turn' if 'poll' in w else w]+=1
        v=cnt()
        if v!=k: P.append((time.time()-t)*1000); k=v
        time.sleep(.0015)
    T.append(len(P)-1); R.append(max(b-a for a,b in zip(P,P[1:])) if len(P)>1 else 999); time.sleep(.5)
a=sum(C.values()); print('%.1f pictures/s, longest pause %3.0f ms, %s'%(sum(T)/len(T)/.36,sorted(R)[len(R)//2],', '.join('%s %d%%'%(k,v*100//a) for k,v in C.most_common(4))))
