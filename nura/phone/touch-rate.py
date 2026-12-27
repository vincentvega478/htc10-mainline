# touch-rate.py SECONDS: only listens. How often does the touch sensor report while a finger moves, and how late do the reports arrive?
import glob,os,struct,sys,time,select
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDONLY|os.O_NONBLOCK); end=time.time()+float(sys.argv[1]); last=None; gaps=[]; late=[]; down=0; moved=False; n=0
while time.time()<end:
    if not select.select([f],[],[],.5)[0]: continue
    b=os.read(f,24*64); t=time.time()
    for i in range(0,len(b),24):
        s,u,ty,c,v=struct.unpack('qqHHi',b[i:i+24]); e=s+u/1e6
        if ty==3 and c==57: down+=(v>=0)-(v<0); last=None
        if ty==3 and c in(53,54): moved=True
        if ty==0:
            n+=1; late.append((t-e)*1000)
            if moved and last: gaps.append((e-last)*1000)
            last=e if down>0 else None; moved=False
g=sorted(x for x in gaps if x<200); print(p,n,'reports,',len(gaps),'while moving')
if g: print('time between reports: middle %.1f ms, slowest tenth over %.1f ms, longest %.1f -> about %d per second'%(g[len(g)//2],g[len(g)*9//10],g[-1],1000/g[len(g)//2]))
if late: late.sort(); print('handed on after %.2f ms (middle), %.2f (slowest tenth)'%(late[len(late)//2],late[len(late)*9//10]))
