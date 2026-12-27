# size-test.sh SCALE...: restarts Nura with each display scale and measures scrolling (About), back, and the app overview button
cd /nura/htc10; for f in scroll-page.py drag-page.py back-cost.py key.py; do [ -e $f ] && cp $f /nura/tmp/; done
u() { chroot /nura su user -s /bin/sh -c ". /tmp/env.sh; $1"; }
for z in "$@"; do sh nura-stop >/dev/null 2>&1; sh nura-start gpu $z >/dev/null; sleep 7; mountpoint -q /nura/sys/kernel/debug || mount --bind /sys/kernel/debug /nura/sys/kernel/debug
x=$(pidof phosh | cut -d" " -f1); tr "\0" "\n" < /proc/$x/environ | grep -E "^(WAYLAND_DISPLAY|XDG_[A-Z_]*|DBUS_SESSION_BUS_ADDRESS|HOME|USER|LANG|PATH|GSK_[A-Z_]*)=" | sed "s/^/export /" > /nura/tmp/env.sh
echo "== size $z"; u "grim -s 0.4 /tmp/s/home$z.png"; u "gnome-control-center system about" >/dev/null 2>&1 & sleep 3; echo "scroll: $(chroot /nura python3 /tmp/drag-page.py 2.5 | tail -1)"; u "grim -s 0.4 /tmp/s/about$z.png"
for i in 1 2 3 4; do chroot /nura python3 /tmp/key.py 120; done; u "grim -s 0.4 /tmp/s/x.png"; for p in $(pidof gnome-control-center); do kill $p; done; sleep .5; u gnome-control-center >/dev/null 2>&1 & sleep 2.5; echo "back: $(chroot /nura python3 /tmp/back-cost.py 3 2>&1 | tail -1)"; for p in $(pidof gnome-control-center); do kill $p; done; done
