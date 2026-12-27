# Press power 6 times (off, on, ...); log light and pictures in separate threads, with the time since the press
import os,struct,time,glob,re,threading
f=[os.open("/dev/input/"+n.split("/")[4],os.O_RDWR) for n in glob.glob("/sys/class/input/event*/device/name") if "pwrkey" in open(n).read()][0]
ev=lambda v: os.write(f,struct.pack("qqHHi",0,0,1,116,v)+bytes(24))
b=glob.glob("/sys/class/backlight/*/bl_power")[0]; L=[]; F=[]; T=[0]; run=[1]
def light():
    last=None
    while run[0]:
        v=0 if open(b).read().strip()!="0" else int(open(b.replace("bl_power","brightness")).read())
        if v!=last: L.append((time.time(),v)); last=v
        time.sleep(.003)
def pic():
    last=None; g=open("/sys/kernel/debug/dri/0/state")
    while run[0]:
        g.seek(0); m=re.search(r"\tfb=([1-9]\d*)",g.read()); c=m and m[1]
        if c!=last: F.append((time.time(),c)); last=c
        time.sleep(.003)
for t in (light,pic): threading.Thread(target=t).start()
dpms=lambda:open("/sys/class/drm/card0-DSI-1/dpms").read().strip()
time.sleep(.3)
for i in range(6):
    w="off" if dpms()=="On" else "on"; del L[:],F[:]; t=time.time(); ev(1); time.sleep(.1); ev(0); time.sleep(2.6)
    print(w,"| light",*["%.3f:%d"%(a-t,v) for a,v in L],"| pictures",*["%.3f"%(a-t) for a,v in F if v])
run[0]=0
