# touch-read.py SECONDS: only listens. Time from the sensor's signal to the finished report (= reading it over the wire), and the report rate while moving.
import glob,os,struct,sys,time,re
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDONLY|os.O_NONBLOCK); I=os.open('/proc/interrupts',os.O_RDONLY)
def irqs():
    s=os.pread(I,60000,0).decode(); r=q=0
    for l in s.split('\n'):
        if 'rmi4_i2c' in l: r=sum(map(int,re.findall(r' (\d+)(?= )',l)[:4]))
        elif ' i2c_qup' in l: q=sum(int(x) for x in l.split()[1:5] if x.isdigit())
    return r,q
end=time.time()+float(sys.argv[1]); k,q0=irqs(); k0=k; sig=None; rd=[]; gaps=[]; last=None; down=0; mv=False; per=[]; qs=0
while time.time()<end:
    r,q=irqs(); t=time.time()
    if r!=k:
        k=r; sig=t; qs=q
    try: b=os.read(f,24*64)
    except BlockingIOError: b=b''
    for i in range(0,len(b),24):
        s,u,ty,c,v=struct.unpack('qqHHi',b[i:i+24]); e=s+u/1e6
        if ty==3 and c==57: down+=(v>=0)-(v<0); last=None if v>=0 else last
        if ty==3 and c in(53,54): mv=True
        if ty==0:
            if sig: rd.append((e-sig)*1000); sig=None
            if mv and last and e-last<.1: gaps.append((e-last)*1000)
            last=e if down>0 else None; mv=False
r,q=irqs(); md=lambda a: sorted(a)[len(a)//2] if a else -1
print('%d signals, %d line interrupts each'%(r-k0,(q-q0)//max(1,r-k0))); print('reading one report: middle %.1f ms, longest %.1f'%(md(rd),max(rd or [-1])))
print('while moving: %d reports, one every %.1f ms (middle), slowest tenth over %.1f ms'%(len(gaps),md(gaps),sorted(gaps)[len(gaps)*9//10] if gaps else -1))
