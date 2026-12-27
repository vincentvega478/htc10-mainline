# gl-faults.sh N: open Settings drawn by the graphics chip, open a page, close; N times. Counts "gpu fault" bursts.
x=$(for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = phosh ] && echo $d; done | head -1); E=$(tr "\0" "\n" < $x/environ | grep -E "^(WAYLAND_DISPLAY|XDG_[A-Z_]*|DBUS_SESSION_BUS_ADDRESS|HOME|USER|LANG|PATH)=" | tr "\n" " "); u() { chroot /nura su user -s /bin/sh -c "env $E $1"; }
cat > /nura/tmp/t3.py <<'P'
import os,struct,time,glob,fcntl
p=[d for d in glob.glob('/dev/input/event*') if 'S3708' in open('/sys/class/input/%s/device/name'%os.path.basename(d)).read()][0]
f=os.open(p,os.O_RDWR); MX,MY=[struct.unpack('6i',fcntl.ioctl(f,0x80184540+c,bytes(24)))[2] for c in (53,54)]; n=int(time.time())%20000+30000
def ev(*l): os.write(f,b''.join(struct.pack('qqHHi',0,0,*x) for x in l)+struct.pack('qqHHi',0,0,0,0,0))
for x,y,w in ((600,1300,.6),(80,165,.4),(1370,165,.35)):
    x=x*MX//1440; y=y*MY//2560; n+=1; ev((3,47,0),(3,57,n),(3,53,x),(3,54,y),(3,58,60),(1,330,1),(3,0,x),(3,1,y)); time.sleep(.05); ev((3,47,0),(3,57,-1),(1,330,0)); time.sleep(w)
P
b=0; i=0; while [ $i -lt $1 ]; do n=$(dmesg | grep -c "gpu fault"); u "GSK_RENDERER=gl gnome-control-center" >/dev/null 2>&1 & sleep 1.9; chroot /nura python3 /tmp/t3.py; m=$(dmesg | grep -c "gpu fault"); [ $m -gt $n ] && b=$((b+1)); i=$((i+1)); done; echo "$1 runs, $b with graphics errors"; cat /sys/module/gemshare/parameters/state 2>/dev/null
