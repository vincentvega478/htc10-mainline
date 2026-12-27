# chip-time.py: graphics chip time and cycles per program (from fdinfo) during the back animation, a swipe over the list and standing still
import os,struct,time,glob,fcntl,re
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]; n=int(time.time())%20000+42000; D=os.open('/sys/kernel/debug/dri/0/debug/core_irq',os.O_RDONLY)
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def dn(x,y):
    global n; n+=1; x=x*MX//1440; y=y*MY//2560; ev((3,47,0),(3,57,n),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y))
def up(): ev((3,47,0),(3,57,-1),(1,330,0))
def tap(x,y): dn(x,y); time.sleep(.07); up()
def cnt():
    s=os.pread(D,8000,0).decode(); i=s.index('[0, 16]'); return int(s[i:].split('count:')[1].split()[0])
def use():
    r={}
    for d in glob.glob('/proc/[0-9]*'):
        try:
            c=open(d+'/comm').read().strip(); seen=set()
            for i in os.listdir(d+'/fd'):
                if 'dri/' not in os.readlink(d+'/fd/'+i): continue
                s=open(d+'/fdinfo/'+i).read(); k=re.search(r'drm-client-id:\s*(\d+)',s); e=re.search(r'drm-engine-gpu:\s*(\d+)',s); y=re.search(r'drm-cycles-gpu:\s*(\d+)',s)
                if k and e and k[1] not in seen: seen.add(k[1]); a=r.get(c,(0,0)); r[c]=(a[0]+int(e[1]),a[1]+int(y[1] if y else 0))
        except OSError: pass
    return r
def run(name,fn,ms):
    a=use(); k=cnt(); t=time.time(); fn(); time.sleep(max(0,ms/1e3-(time.time()-t))); T=time.time()-t; b=use(); k=cnt()-k
    print('%-6s %3d pictures in %.0f ms:'%(name,k,T*1000),', '.join('%s %.1f ms = %.1f ms and %.1f M cycles a picture'%(c,(b[c][0]-a.get(c,(0,0))[0])/1e6,(b[c][0]-a.get(c,(0,0))[0])/1e6/max(k,1),(b[c][1]-a.get(c,(0,0))[1])/1e6/max(k,1)) for c in b if b[c][0]>a.get(c,(0,0))[0]+1e5))
def swipe():
    dn(720,2000); s=time.time()
    while time.time()-s<.6: q=(time.time()-s)/.6; ev((3,47,0),(3,53,720*MX//1440),(3,54,int((2000-1200*q)*MY/2560))); time.sleep(.008)
    up()
tap(600,1300); time.sleep(1.4)
for i in range(2): run('back',lambda:tap(80,165),420); time.sleep(.8); tap(600,1300); time.sleep(1.2)
tap(80,165); time.sleep(1); run('swipe',swipe,620); time.sleep(1.2); run('still',lambda:0,500)
