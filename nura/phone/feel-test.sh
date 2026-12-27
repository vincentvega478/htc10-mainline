# feel-test.sh "ENV" ...: for each set of extra environment: open Settings, time open/back/close (button-time.py) and the back animation (back-cost.py)
mountpoint -q /nura/sys/kernel/debug || mount --bind /sys/kernel/debug /nura/sys/kernel/debug
cp /nura/htc10/button-time.py /nura/htc10/back-cost.py /nura/tmp/; x=$(for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = phosh ] && echo $d; done | head -1); E=$(tr "\0" "\n" < $x/environ | grep -E "^(WAYLAND_DISPLAY|XDG_[A-Z_]*|DBUS_SESSION_BUS_ADDRESS|HOME|USER|LANG|PATH|GSK_[A-Z_]*)=" | tr "\n" " "); u() { chroot /nura su user -s /bin/sh -c "env $E $1"; }
k() { for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = gnome-control-c ] && kill ${d#/proc/}; done; sleep .6; }; f0=$(dmesg | grep -c "gpu fault")
for e in "$@"; do k; echo "== $e"; u "$e gnome-control-center" >/run/v.log 2>&1 & sleep 2.4; chroot /nura python3 /tmp/back-cost.py 4 2>&1 | tail -1; chroot /nura python3 /tmp/button-time.py 3 2>&1 | grep -vE "^back"; done
echo "graphics errors $(( $(dmesg | grep -c "gpu fault")-f0 )), $(grep -E "^Total:" /sys/kernel/debug/dri/0/gem | tail -1), hottest $(cat /sys/class/thermal/thermal_zone*/temp | sort -n | tail -1)"
