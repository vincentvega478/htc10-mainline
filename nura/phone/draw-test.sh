# draw-test.sh MODE SCALE "ENV" NAME ANIMATIONS(true|false): restart Nura that way and measure. Pictures of the screen go to /run/shot-NAME-*.png
export PATH=/usr/local/bin:$PATH; cd /nura/htc10; echo "$3" > /nura/etc/nura-env; sh nura-stop >/dev/null 2>&1; sh nura-start $1 $2 >/dev/null; cp draw-cost.py /nura/tmp/; sleep 7
x=$(for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = phosh ] && echo $d; done | head -1); E=$(tr "\0" "\n" < $x/environ | grep -E "^(WAYLAND_DISPLAY|XDG_[A-Z_]*|DBUS_SESSION_BUS_ADDRESS|HOME|USER|GSK_[A-Z_]*|GDK_[A-Z_]*|LANG|PATH)=" | tr "\n" " ")
u() { chroot /nura su user -s /bin/sh -c "exec env $E $1" >/run/u.log 2>&1; }; shot() { u "grim -s 0.25 /tmp/s.png"; cp /nura/tmp/s.png /run/shot-$N-$1.png; }; N=$4
C="chroot /nura python3 /tmp/draw-cost.py"; u "gsettings set org.gnome.desktop.interface enable-animations ${5:-false}"; echo "##### $N: $1 scale $2 $3 animations ${5:-false}"; f0=$(dmesg | grep -c "gpu fault")
$C "top panel" drag,720,4,720,1900,600 wait,500 drag,720,2500,720,500,600 wait,400; 
(u gnome-control-center &); sleep 4; $C "back to the list" tap,80,190 wait,900; shot settings
$C "settings list" drag,720,2000,720,800,500 wait,200 drag,720,800,720,2000,500 wait,200 drag,720,2000,720,800,500 wait,200 drag,720,800,720,2000,500 wait,200
shot after; $C "open a page" tap,720,1500 wait,600; shot page; $C "app away and back" drag,720,2556,720,1300,400 wait,800; shot home; echo "graphics errors: $(( $(dmesg | grep -c "gpu fault")-f0 )), hottest $(($(cat /sys/class/thermal/thermal_zone*/temp | sort -n | tail -1)/1000))"
