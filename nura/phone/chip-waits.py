# chip-waits.py: Settings open on its list. Opens Apps, goes back; during the back animation lists each wait of Settings for the graphics chip: which call, from when to when (ms), and the chip's speed then
import os,struct,time,glob,fcntl,collections
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]; n=int(time.time())%20000+42000
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def tap(x,y):
    global n; n+=1; x=x*MX//1440; y=y*MY//2560; ev((3,47,0),(3,57,n),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y)); time.sleep(.07); ev((3,47,0),(3,57,-1),(1,330,0))
q=[d for d in glob.glob('/proc/[0-9]*') if os.path.exists(d+'/comm') and open(d+'/comm').read().strip()=='gnome-control-c'][-1]; sc=os.open(q+'/syscall',os.O_RDONLY); g=lambda:int(open('/sys/kernel/debug/clk/gfx3d_clk_src/clk_rate').read())//1000000
tap(600,1300); time.sleep(1.4); tap(80,165); time.sleep(.9); tap(600,1300); time.sleep(1.2); tap(80,165); t=time.time(); L=[]; N={0x40:'info',0x44:'CPU_PREP',0x46:'SUBMIT',0x47:'WAIT_FENCE',0x4b:'QUERY'}
while time.time()-t<.4:
    a=os.pread(sc,300,0).decode().split(); w='run' if a[0]=='running' else 'poll' if a[0]=='73' else ('ioctl '+N.get(int(a[2],16)&255,a[2]) if a[0]=='29' else 'sys'+a[0]); z=(time.time()-t)*1000
    if not L or L[-1][0]!=w: L.append([w,z,z,g()])
    L[-1][2]=z; time.sleep(.0004)
print(' '.join('%s@%.0f+%.0f(%d)'%(w,a,b-a,c) for w,a,b,c in L if b-a>1.5))
C=collections.Counter()
for w,a,b,c in L: C[w]+=b-a
print(', '.join('%s %.0f ms'%x for x in C.most_common(6)))
