# scroll-page.py [N]: swipes the page that is open up and down N times like a thumb; for each: pictures a second, longest pause, processor time of the program and the compositor,
# and what the program's main thread was doing (runs / waits for the chip / waits for its turn)
import os,struct,sys,time,glob,fcntl,collections
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]
D=os.open('/sys/kernel/debug/dri/0/debug/core_irq',os.O_RDONLY); n=int(time.time())%20000+22000
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def cnt():
    s=os.pread(D,8000,0).decode(); i=s.index('[0, 16]'); return int(s[i:].split('count:')[1].split()[0])
def pid(c): return [d[6:] for d in glob.glob('/proc/[0-9]*') if os.path.exists(d+'/comm') and open(d+'/comm').read().strip()==c]
def cpu(q): v=open('/proc/%s/stat'%q).read().rsplit(')',1)[1].split(); return (int(v[11])+int(v[12]))*10
def swipe(y0,y1,q,h,after=.7,dur=.35):
    global n; n+=1; sc=os.open('/proc/%s/syscall'%q,os.O_RDONLY); a,b=cpu(q),cpu(h); k=cnt(); T=[]; W=collections.Counter(); X=720*MX//1440; t=time.time(); up=False; last=0; N=0
    ev((3,47,0),(3,57,n),(3,53,X),(3,54,y0*MY//2560),(3,58,60),(1,330,1))
    while True:
        z=time.time()-t
        if z>dur+after: break
        if z<dur and z-last>.008: ev((3,47,0),(3,54,int((y0+(y1-y0)*z/dur)*MY/2560))); last=z
        elif z>=dur and not up: ev((3,47,0),(3,57,-1),(1,330,0)); up=True
        v=cnt()
        if v!=k: T.append(z*1000); k=v
        s=os.pread(sc,200,0).decode().split(); W['works' if s[0]=='running' else 'chip' if s[0]=='29' else 'turn' if s[0]=='73' else 'sys'+s[0]]+=1; N+=1
        time.sleep(.002)
    os.close(sc); g=[(b2-a2,a2) for a2,b2 in zip(T,T[1:])]; m=max(g) if g else (0,0)
    print('%2d pictures = %4.1f/s, longest pause %3.0f ms (at %4.0f), program %3d ms, compositor %3d ms: %s'%(len(T),len(T)/((T[-1]-T[0])/1000) if len(T)>1 else 0,m[0],m[1],cpu(q)-a,cpu(h)-b,', '.join('%s %d%%'%(w,c*100/N) for w,c in W.most_common(4))),flush=True)
if __name__=='__main__':
    q=pid(sys.argv[2] if len(sys.argv)>2 else 'gnome-control-c')[-1]; h=pid('phoc')[0]
    for i in range(int(sys.argv[1]) if len(sys.argv)>1 else 3): swipe(1900,900,q,h); swipe(900,1900,q,h)
