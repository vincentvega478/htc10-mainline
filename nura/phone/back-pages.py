# back-pages.py PAGE...: Settings must be open. Opens each page by name, presses back, and tells how the pictures come after lifting the finger (ms) and Settings' processor time
import os,struct,sys,time,glob,fcntl,subprocess
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]
D=os.open('/sys/kernel/debug/dri/0/debug/core_irq',os.O_RDONLY); n=int(time.time())%20000+12000
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def cnt():
    s=os.pread(D,8000,0).decode(); i=s.index('[0, 16]'); return int(s[i:].split('count:')[1].split()[0])
def pid(c):
    return [d[6:] for d in glob.glob('/proc/[0-9]*') if os.path.exists(d+'/comm') and open(d+'/comm').read().strip()==c]
def cpu(q): v=open('/proc/%s/stat'%q).read().rsplit(')',1)[1].split(); return (int(v[11])+int(v[12]))*10
def back(q,wait=.8,x=80,y=165):
    global n; n+=1; x=x*MX//1440; y=y*MY//2560; c=cpu(q); k=cnt()
    ev((3,47,0),(3,57,n),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y)); time.sleep(.07); ev((3,47,0),(3,57,-1),(1,330,0)); t=time.time(); T=[]
    while time.time()-t<wait:
        v=cnt()
        if v!=k: T.append((time.time()-t)*1000); k=v
        time.sleep(.003)
    E=[x for x in T if x<600]; g=[(b-a,a) for a,b in zip([0]+E,E)]; m=max(g) if g else (0,0)
    return 'pictures %2d, last %4.0f, longest pause %3.0f (at %3.0f), processor %3d ms'%(len(E),E[-1] if E else -1,m[0],m[1],cpu(q)-c)
if __name__=='__main__':
    e=dict(x.split('=',1) for x in open('/proc/%s/environ'%pid('phosh')[0]).read().split('\0') if '=' in x); q=pid('gnome-control-c')[-1]
    for a in sys.argv[1:]:
        s=subprocess.Popen(['gnome-control-center',a],env=e,user=10000,group=10000,extra_groups=[],stdout=-3,stderr=-3); t=time.time()
        while s.poll() is None and time.time()-t<4: time.sleep(.02)
        time.sleep(.9); print('%-18s'%a,back(q),flush=True)
        if not os.path.exists('/proc/%s'%q): print('Settings is gone'); break
