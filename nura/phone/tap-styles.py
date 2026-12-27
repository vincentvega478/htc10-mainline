# tap-styles.py: opens a Settings page and presses the on-screen back button in different ways; says for each whether the page went back
import sys,time,os; sys.path.insert(0,'/tmp'); import importlib.util
s=importlib.util.spec_from_file_location('sp','/tmp/scroll-page.py'); m=importlib.util.module_from_spec(s); s.loader.exec_module(m); n=[40000]
def touch(x,y,hold,dx=0,dy=0):
    n[0]+=1; P=lambda a,b:((3,53,int(a*m.MX/1440)),(3,54,int(b*m.MY/2560))); m.ev((3,47,0),(3,57,n[0]),*P(x,y),(3,58,60),(1,330,1)); t=time.time()
    while time.time()-t<hold:
        if dx or dy: q=min(1,(time.time()-t)/hold); m.ev((3,47,0),*P(x+dx*q,y+dy*q))
        time.sleep(.008)
    m.ev((3,47,0),(3,57,-1),(1,330,0))
def went(wait=.6):
    k=m.cnt(); t=time.time(); T=[]
    while time.time()-t<wait:
        v=m.cnt()
        if v!=k: T.append((time.time()-t)*1000); k=v
        time.sleep(.003)
    return T
import subprocess
def title(): # the header without the buttons at its ends: tells the list from a page
    return subprocess.run(['su','user','-s','/bin/sh','-c','. /tmp/env.sh; grim -t ppm -g "120,38 120x36" -'],stdout=subprocess.PIPE).stdout
import glob,struct
K=os.open([d for d in glob.glob('/dev/input/event*') if 'htc-touch' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0],os.O_WRONLY)
def key(): # the touch button below the screen
    for v in (1,0): os.write(K,struct.pack('qqHHi',0,0,1,158,v)+struct.pack('qqHHi',0,0,0,0,0)); time.sleep(.07)
    time.sleep(.6)
key(); touch(600,1520,.07); time.sleep(1.2); key(); time.sleep(.5); B=(90,190); ok=0; R=int(sys.argv[1]) if len(sys.argv)>1 else 1; home=title()
S=(('quick 30 ms',(*B,.03)),('normal 70 ms',(*B,.07)),('long 700 ms',(*B,.7)),('slid 25 down',(*B,.12,0,25)),('slid 40 right',(*B,.12,40,0)),('slid 40 down',(*B,.12,0,40)),('slid 50 up',(*B,.12,0,-50)),('slid 70 down',(*B,.15,0,70)),('a bit right',(150,190,.07)),('edge swipe',(5,1300,.18,700,0)),('swipe right',(300,1300,.2,800,0)))
C={}
for r in range(R):
    for name,a in S:
        key()
        touch(600,1520,.07); time.sleep(1.1)
        if title()==home: print(name,'?'); continue
        touch(*a); time.sleep(.7); print('%-14s %s'%(name,'back' if title()==home else 'STAYED'),flush=True)
