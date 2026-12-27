# feel.py MAG:MS ... : plays each (MAG 0..1) and says how much the motion sensor shakes before and during it. Root, on the phone: chroot /nura python3 /tmp/feel.py 0.5:200
import fcntl,os,struct,sys,time,glob
ev=[e for e in glob.glob('/sys/class/input/event*') if open(e+'/device/name').read().strip()=='htc10-vibration'][0]
f=os.open('/dev/input/'+os.path.basename(ev),os.O_RDWR)
acc=[d for d in glob.glob('/sys/bus/iio/devices/iio:device*') if 'accel' in open(d+'/name').read()][0]
fd=[os.open(acc+'/in_accel_%s_raw'%a,os.O_RDONLY) for a in 'xyz']
def shake(s):
    v=[]; e=time.monotonic()+s
    while time.monotonic()<e: v.append([int(os.pread(x,32,0)) for x in fd])
    r=[]
    for k in range(3):
        c=[a[k] for a in v]; m=sum(c)/len(c); r.append((sum((q-m)**2 for q in c)/len(c))**.5)
    return len(v),len(set(map(tuple,v))),r
def play(mag,ms):
    b=bytearray(struct.pack('HhHHHHH',0x50,-1,0,0,0,ms,0)+b'\0\0'+struct.pack('HH',int(mag*0xffff),0)); b+=bytes(48-len(b))
    fcntl.ioctl(f,0x40304580,b); i=struct.unpack_from('h',b,2)[0]
    os.write(f,struct.pack('qqHHi',0,0,0x15,i,1)); return i
for a in sys.argv[1:]:
    m,ms=a.split(':'); m=float(m); ms=int(ms); time.sleep(.5); q=shake(.5); i=play(m,ms); d=shake(max(ms/1000,.1)); time.sleep(.1)
    print('%4.2f %4d ms: still %s | playing %s (%d values)'%(m,ms,' '.join('%5.1f'%x for x in q[2]),' '.join('%5.1f'%x for x in d[2]),d[1])); fcntl.ioctl(f,0x40044581,i)
