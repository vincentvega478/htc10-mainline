# latency.py X Y [N]: put a finger down at X,Y (kernel coordinates) and lift it; time until the first and the last new picture starts to go to the screen
import os,struct,sys,time,glob
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_WRONLY); D='/sys/kernel/debug/dri/0/debug/core_irq'
def ev(*l):
    b=b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0); os.write(f,b)
def cnt():
    for l in open(D):
        if l.startswith('IRQ=[0, 16]'): return int(l.split('count:')[1].split()[0])
x,y,n=int(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]) if len(sys.argv)>3 else 5; idn=2000; a=[];b=[];c=[]
for i in range(n):
    time.sleep(1.2); s=cnt(); t=time.time(); idn+=1; ev((3,47,0),(3,57,idn),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y)); first=last=None; k=s; up=False; m=0
    while time.time()-t<.9:
        v=cnt(); z=(time.time()-t)*1000
        if v!=k:
            m+=v-k; k=v; last=z
            if first is None: first=z
        if not up and z>60: ev((3,47,0),(3,57,-1),(1,330,0)); up=True
    a.append(first or -1); b.append(last or -1); c.append(m)
print('first picture after',' '.join('%.0f'%v for v in a),'ms; last after',' '.join('%.0f'%v for v in b),'ms; pictures',c)
