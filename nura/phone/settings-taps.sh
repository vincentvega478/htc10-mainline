# settings-taps.sh: System page, open each of its rows by touch and time until Settings' main thread answers (every 0.1 s, longest gap)
x=$(for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = phosh ] && echo $d; done | head -1); E=$(tr "\0" "\n" < $x/environ | grep -E "^(WAYLAND_DISPLAY|XDG_[A-Z_]*|DBUS_SESSION_BUS_ADDRESS|HOME|USER|GSK_[A-Z_]*|LANG|PATH)=" | tr "\n" " ")
u() { chroot /nura su user -s /bin/sh -c "env $E $1"; }
cat > /nura/tmp/ping.py <<'P'
import time,sys
from gi.repository import Gio
b=Gio.bus_get_sync(Gio.BusType.SESSION); end=time.time()+float(sys.argv[1]); w=0; at=0; t0=time.time(); e=''
while time.time()<end:
    t=time.time()
    try: b.call_sync('org.gnome.Settings','/org/gnome/Settings','org.gtk.Actions','List',None,None,Gio.DBusCallFlags.NO_AUTO_START,30000,None)
    except Exception as x: e=str(x)[:90]
    d=time.time()-t
    if d>w: w=d; at=t-t0
    time.sleep(.05)
print('   longest time without an answer: %.2f s (at %.1f s) %s'%(w,at,e))
P
u "python3 -c 'import gi'" 2>&1 | tail -1; NOWATCH=1; export NOWATCH; cp /nura/htc10/tap.py /nura/tmp/
u "gnome-control-center system" >/dev/null 2>&1 & sleep 3; n=0
for y in 370 510 650 790 930; do n=$((n+1)); echo "row $n"; (sleep .3; NOWATCH=1 chroot /nura python3 /tmp/tap.py tap 600 $y >/dev/null 2>&1) & u "python3 /tmp/ping.py 3.5"; u "grim -s 0.25 /tmp/s.png"; cp /nura/tmp/s.png /run/sub-$n.png; NOWATCH=1 chroot /nura python3 /tmp/tap.py tap 80 170 >/dev/null 2>&1; done
