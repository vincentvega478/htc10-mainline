# app-stall.sh COMMAND SECONDS: start a program as the user does and show where its main thread waits, every 0.25 s when it changes
x=$(for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = phosh ] && echo $d; done | head -1); E=$(tr "\0" "\n" < $x/environ | grep -E "^(WAYLAND_DISPLAY|XDG_[A-Z_]*|DBUS_SESSION_BUS_ADDRESS|HOME|USER|GSK_[A-Z_]*|GDK_[A-Z_]*|LANG|PATH)=" | tr "\n" " ")
echo "$E"; echo "last page: $(chroot /nura su user -s /bin/sh -c "env $E gsettings get org.gnome.Settings last-panel")"
[ -n "$1" ] && { chroot /nura su user -s /bin/sh -c "exec env $E G_MESSAGES_DEBUG= $1" >/run/app.log 2>&1 & }
n=$(($2*4)); i=0; l=; while [ $i -lt $n ]; do p=$(for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = gnome-control-c ] && echo ${d#/proc/}; done | tail -1)
 [ -n "$p" ] && { w="$(cat /proc/$p/wchan) $(awk '{print $3}' /proc/$p/stat)"; c=$(awk '{print $14+$15}' /proc/$p/stat); [ "$w" != "$l" ] && echo "$((i/4)).$((i%4*25)) s: pid $p $w, $((c*10)) ms used"; l=$w; }; usleep 250000; i=$((i+1)); done
cut -c1-230 /run/app.log
