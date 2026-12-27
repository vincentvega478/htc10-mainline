# Send touches through the phone's own touch device: tap.py tap X Y | swipe X1 Y1 X2 Y2 [ms]  (screen points 0..1440, 0..2560), then report redraws.
import struct,sys,time,fcntl,glob,re,os,threading
D=None
for n in glob.glob('/sys/class/input/event*/device/name'):
    if 'Synaptics' in open(n).read(): D='/dev/input/'+n.split('/')[4]
f=os.open(D,os.O_RDWR)
def absmax(c): b=fcntl.ioctl(f,0x80184540+c,bytes(24)); return struct.unpack('6i',b)[2]
mx,my=absmax(0x35),absmax(0x36)
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,t,c,v) for t,c,v in l+((0,0,0),)))
def pos(x,y): X,Y=int(x*mx/1440),int(y*my/2560); return (3,0x35,X),(3,0x36,Y),(3,0,X),(3,1,Y)
# count pictures: the display state names the buffer on show; it changes with every new picture
N=[0]; stop=[0]; T=[]
def watch():
    if os.environ.get('NOWATCH'): return # asking for the state holds the display up; count graphics chip interrupts instead
    last=None; g=open('/sys/kernel/debug/dri/0/state')
    while not stop[0]:
        g.seek(0); m=re.search(r'\tfb=([1-9]\d*)',g.read()); c=m and m[1]
        if last and c!=last: N[0]+=1; T.append(time.time())
        last=c; time.sleep(.004)
W=threading.Thread(target=watch); W.start()
a=sys.argv; p=list(map(int,a[2:6])); t0=time.time(); ev((3,0x2f,0),(3,0x39,1000),(1,0x14a,1),*pos(p[0],p[1]))
if a[1]=='swipe':
    ms=int(a[6]) if len(a)>6 else 400; n=ms//16
    for i in range(1,n+1): time.sleep(.016); ev((3,0x2f,0),*pos(p[0]+(p[2]-p[0])*i/n,p[1]+(p[3]-p[1])*i/n))
else: time.sleep(.08)
ev((3,0x2f,0),(3,0x39,-1),(1,0x14a,0)); time.sleep(2.5); stop[0]=1; W.join(); d=T[-1]-T[0] if len(T)>1 else 0; print('%s: %d pictures, %.1f per second while moving, first after %.2f s'%(a[1],N[0],(N[0]-1)/d if d else 0,T[0]-t0 if T else -1))
