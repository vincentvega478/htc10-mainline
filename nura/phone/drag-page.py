# drag-page.py [SECONDS] [PROGRAM] [RANGE]: page must be at its top; keeps a finger on the open page and moves it up and down; says how smooth that is
import math,os,sys,time,collections; sys.path.insert(0,'/tmp'); sys.argv,A=sys.argv[:1],sys.argv
import importlib.util; s=importlib.util.spec_from_file_location('sp','/tmp/scroll-page.py'); m=importlib.util.module_from_spec(s); s.loader.exec_module(m)
S=float(A[1]) if len(A)>1 else 3; R=int(A[3]) if len(A)>3 else 400; q=m.pid(A[2] if len(A)>2 else 'gnome-control-c')[-1]; h=m.pid('phoc')[0]
sc=os.open('/proc/%s/syscall'%q,os.O_RDONLY); X=720*m.MX//1440; y=lambda z:int((1700-R*(1-math.cos(2*math.pi*z/1.3))/2)*m.MY/2560); t=time.time(); m.ev((3,47,0),(3,57,31111),(3,53,X),(3,54,y(0)),(3,58,60),(1,330,1)); T=[]; W=collections.Counter(); last=0; k=None; a=b=0
while True:
    z=time.time()-t
    if z>S+.4: break
    if z-last>.008: m.ev((3,47,0),(3,54,y(z))); last=z
    if z<.4: time.sleep(.002); continue
    if k is None: k=m.cnt(); a,b=m.cpu(q),m.cpu(h)
    v=m.cnt()
    if v!=k: T.append(z*1000); k=v
    r=os.pread(sc,200,0).decode().split(); W['works' if r[0]=='running' else 'chip' if r[0]=='29' else 'turn' if r[0]=='73' else 'sys'+r[0]]+=1; time.sleep(.002)
a,b=m.cpu(q)-a,m.cpu(h)-b; m.ev((3,47,0),(3,57,-1),(1,330,0)); g=sorted(y-x for x,y in zip(T,T[1:])); n=max(1,len(T)); N=sum(W.values())
print('%4.1f pictures/s, longest pause %3.0f ms, 1 in 20 longer than %3.0f, a picture costs program %4.1f + compositor %4.1f ms; %s'%(len(T)/S,g[-1] if g else -1,g[int(len(g)*.95)] if g else -1,a/n,b/n,', '.join('%s %d%%'%(w,c*100/N) for w,c in W.most_common(4))))
