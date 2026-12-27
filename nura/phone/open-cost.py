# open-cost.py ROUNDS [NAME...]: Settings must be open on its list, size 3.5. Taps entries of the list, goes back with the touch button; for each: when the first picture comes, the longest pause
# and when it comes, when the page stands still, 'stood still' = all the time beyond 20 ms per picture, processor time of Settings' main thread and of all its threads (ms after lifting the finger)
import os,struct,sys,time,glob,fcntl
dev=lambda n:[d for d in glob.glob('/dev/input/event*') if n in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(dev('S3708'),os.O_RDWR); K=os.open(dev('htc-touch'),os.O_WRONLY); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]
D=os.open('/sys/kernel/debug/dri/0/debug/core_irq',os.O_RDONLY); n=int(time.time())%20000+3000
Y=dict(Network=361,Bluetooth=512,Displays=709,Sound=859,Power=1010,Multitasking=1161,Appearance=1312,Apps=1509,Notifications=1659,Search=1810,Accounts=1961,Wellbeing=2112,Mouse=2309)
def ev(fd,*l): os.write(fd,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
def cnt(): s=os.pread(D,8000,0).decode(); i=s.index('[0, 16]'); return int(s[i:].split('count:')[1].split()[0])
def pid(c): return [d[6:] for d in glob.glob('/proc/[0-9]*') if os.path.exists(d+'/comm') and open(d+'/comm').read().strip()==c][-1]
q=pid('gnome-control-c')
def ran(t):
    try: return int(open('/proc/%s/task/%s/schedstat'%(q,t)).read().split()[0])
    except OSError: return 0 # this thread has just ended
def cpu(main): return (ran(q) if main else sum(ran(t) for t in os.listdir('/proc/%s/task'%q)))/1e6
def back():
    for v in (1,0): ev(K,(1,158,v)); time.sleep(.05)
def opening(y,wait=.85):
    global n; n+=1; X=600*MX//1440; Z=y*MY//2560; ev(f,(3,47,0),(3,57,n),(3,53,X),(3,54,Z),(3,58,60),(1,330,1),(3,0,X),(3,1,Z)); time.sleep(.06); a,b=cpu(1),cpu(0); k=cnt(); ev(f,(3,47,0),(3,57,-1),(1,330,0)); t=time.time(); T=[0]
    while time.time()-t<wait:
        v=cnt()
        if v!=k: T.append((time.time()-t)*1000); k=v
        time.sleep(.003)
    g=[(y-x,x) for x,y in zip(T,T[1:])]; m=max(g) if g else (0,0); return len(T)-1,m[0],m[1],T[-1],cpu(1)-a,cpu(0)-b,sum(x[0]-20 for x in g if x[0]>20)
if __name__=='__main__':
    R=int(sys.argv[1]); N=sys.argv[2:] or list(Y); S=[[] for _ in range(R)]
    for r in range(R):
        for a in N: S[r].append(opening(Y[a])); back(); time.sleep(.55)
    for i,a in enumerate(N): print('%-14s'%a,' | '.join('pause %3.0f at %3.0f, still at %3.0f, main %3.0f all %3.0f, stood still %3.0f'%(x[1],x[2],x[3],x[4],x[5],x[6]) for x in (S[r][i] for r in range(R))))
    for r in range(R): L=S[r]; print('round %d: average pause %.0f, stood still %.0f, main thread %.0f, all %.0f ms'%(r+1,sum(x[1] for x in L)/len(L),sum(x[6] for x in L)/len(L),sum(x[4] for x in L)/len(L),sum(x[5] for x in L)/len(L)))
