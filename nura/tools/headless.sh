#!/bin/sh
export XDG_RUNTIME_DIR=/run/user/0 XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=Phosh:GNOME WLR_BACKENDS=headless WLR_RENDERER=$1 WLR_LIBINPUT_NO_DEVICES=1 LIBGL_ALWAYS_SOFTWARE=1 GSK_RENDERER=${2:-cairo}; mkdir -p -m 700 $XDG_RUNTIME_DIR /run/dbus
printf '[core]\nxwayland=false\n[output:HEADLESS-1]\nmode = 1440x2560\nscale = 4\n' > /tmp/phoc.ini
dbus-daemon --system --fork 2>&1
cat > /tmp/go <<'G'
#!/bin/sh
env | grep WAYLAND_DISPLAY; /usr/libexec/phosh >/mnt/phosh.log 2>&1 & 
for i in 1 2 3; do sleep 9; grim /mnt/shot$i.png 2>&1; ps -o rss,time,args | grep -E "ph[o]sh|ph[o]c" | cut -c1-80; done
kill $PPID
G
chmod +x /tmp/go; timeout 45 dbus-run-session -- phoc -S -C /tmp/phoc.ini -E /tmp/go 2>&1 | tail -40
