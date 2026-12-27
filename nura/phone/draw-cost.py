# draw-cost.py NAME MOVE...: do touches and report pictures sent, longest gap between pictures while moving, and processor time of each program.
# MOVE: tap,X,Y | drag,X1,Y1,X2,Y2,MS | wait,MS
import os,struct,sys,time,glob,fcntl
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]; D=os.open('/sys/kernel/debug/dri/0/debug/core_irq',os.O_RDONLY); idn=int(time.time())%20000+3000
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def cnt():
    s=os.pread(D,8000,0).decode(); i=s.index('[0, 16]'); return int(s[i:].split('count:')[1].split()[0])
def cpu(): # per process, by number: kernel workers change their names
    r={}
    for d in glob.glob('/proc/[0-9]*'):
        try: s=open(d+'/stat').read()
        except OSError: continue
        n=s[s.index('(')+1:s.rindex(')')]; v=s[s.rindex(')')+2:].split(); r[d[6:]]=('kworkers' if n.startswith('kworker') else n,int(v[11])+int(v[12]))
    return r
def down(x,y):
    global idn; idn+=1; ev((3,47,0),(3,57,idn),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y))
def up(): ev((3,47,0),(3,57,-1),(1,330,0))
times=[]; k=cnt(); k0=k
def look(until):
    global k
    while time.time()<until:
        v=cnt()
        if v!=k: times.append((time.time(),v-k)); k=v
        time.sleep(.0005)
c0=cpu(); t0=time.time(); out=[]
for m in sys.argv[2:]:
    a=m.split(','); n=list(map(int,a[1:])); n=[v if len(n)==1 or i==4 else v*MY//2560 if i&1 else v*MX//1440 for i,v in enumerate(n)]; s=time.time(); i0=len(times); k1=k
    if a[0]=='wait': look(s+n[0]/1e3); continue
    down(n[0],n[1])
    if a[0]=='tap': look(s+.06); up(); look(s+.7); g=[x[0] for x in times[i0:]]; out.append('tap: first picture %s ms, %d pictures'%('%.0f'%((g[0]-s)*1000) if g else '-',k-k1))
    else:
        T=n[4]/1e3
        while time.time()<s+T:
            q=(time.time()-s)/T; ev((3,47,0),(3,53,int(n[0]+(n[2]-n[0])*q)),(3,54,int(n[1]+(n[3]-n[1])*q))); look(time.time()+.008)
        up(); g=[s]+[x[0] for x in times[i0:]]; gaps=sorted(b-a for a,b in zip(g,g[1:])) or [0]; out.append('drag: %.1f pictures/s, first %.0f ms, longest gap %.0f ms'%((k-k1)/T,(g[1]-s)*1000 if len(g)>1 else -1,gaps[-1]*1000)); look(time.time()+.15)
c1=cpu(); T=time.time()-t0; u={}
for q,(n,v) in c1.items(): u[n]=u.get(n,0)+(v-c0.get(q,(n,0))[1])*10
print(sys.argv[1]+':',' | '.join(out)); print('   processor ms:',', '.join('%s %d'%(n,u[n]) for n in sorted(u,key=lambda n:-u[n])[:5] if u[n]>10),'in %.1f s'%T)
