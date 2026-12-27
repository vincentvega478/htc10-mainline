# where-waits.py X Y MS PROGRAM...: tap at X,Y (screen points), then look every ~1.5 ms for MS what each program's main thread does (running, or where in the kernel it waits)
import os,struct,sys,time,glob,fcntl,collections
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
P={}
for d in glob.glob('/proc/[0-9]*/task/*'):
    try: c=open(d+'/comm').read().strip(); g=open('/proc/%s/comm'%d.split('/')[2]).read().strip()
    except OSError: continue
    if g in sys.argv[4:] and (d.split('/')[2]==d.split('/')[4] or not c.startswith(('pool','gmain','gdbus','dconf'))): P[d]=(g,c,os.open(d+'/stat',os.O_RDONLY),os.open(d+'/wchan',os.O_RDONLY),collections.Counter(),[])
x=int(sys.argv[1])*MX//1440; y=int(sys.argv[2])*MY//2560; n=int(time.time())%20000+42000
ev((3,47,0),(3,57,n),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y)); time.sleep(.07); ev((3,47,0),(3,57,-1),(1,330,0)); t=time.time(); k=0
while time.time()-t<int(sys.argv[3])/1e3:
    k+=1
    for d,v in P.items():
        try: s=os.pread(v[2],400,0).decode().rsplit(')',1)[1].split()[0]; w='run' if s=='R' else os.pread(v[3],60,0).decode()
        except OSError: continue
        v[4][w]+=1; v[5].append((int((time.time()-t)*1000),w))
    time.sleep(.001)
for d,v in P.items():
    if v[4]['run']+v[4]['do_sys_poll']<k or v[4]['run']>k*.04: print(v[0],v[1],' '.join('%s %d%%'%(w,c*100//k) for w,c in v[4].most_common(5)))
    if d.split('/')[2]==d.split('/')[4]:
        o=[];l=None
        for a,w in v[5]:
            if w!=l: o.append('%d:%s'%(a,w[:14])); l=w
        print('   ',' '.join(o)[:900])
