# key.py CODE [HOLD_S]: presses a touch button through the kernel and counts pictures and pauses after it
import os,struct,sys,time,glob
p=[d for d in glob.glob("/dev/input/event*") if "htc-touch" in open("/sys/class/input/%s/device/name"%os.path.basename(d)).read()][0]; f=os.open(p,os.O_WRONLY)
D=os.open("/sys/kernel/debug/dri/0/debug/core_irq",os.O_RDONLY)
def cnt():
    s=os.pread(D,8000,0).decode(); i=s.index("[0, 16]"); return int(s[i:].split("count:")[1].split()[0])
def ev(c,v): os.write(f,struct.pack("qqHHi",0,0,1,c,v)+struct.pack("qqHHi",0,0,0,0,0))
c=int(sys.argv[1]); h=float(sys.argv[2]) if len(sys.argv)>2 else .08; k=cnt(); t=time.time(); ev(c,1); T=[]; up=False
while time.time()-t<1.2+h:
    if not up and time.time()-t>h: ev(c,0); up=True
    v=cnt()
    if v!=k: T.append((time.time()-t)*1000); k=v
    time.sleep(.003)
g=[b-a for a,b in zip(T,T[1:])]; print("key %d: first picture %4.0f ms, %2d pictures, last %4.0f, longest pause %3.0f"%(c,T[0] if T else -1,len(T),T[-1] if T else -1,max(g) if g else 0))
