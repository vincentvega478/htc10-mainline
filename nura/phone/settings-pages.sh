# settings-pages.sh PAGE...: open each page in one running Settings and time until its main thread answers again; tells of crashes
x=$(for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = phosh ] && echo $d; done | head -1); E=$(tr "\0" "\n" < $x/environ | grep -E "^(WAYLAND_DISPLAY|XDG_[A-Z_]*|DBUS_SESSION_BUS_ADDRESS|HOME|USER|GSK_[A-Z_]*|LANG|PATH)=" | tr "\n" " ")
cat > /nura/tmp/pages.sh <<'S'
pid() { for d in /proc/[0-9]*; do [ "$(cat $d/comm 2>/dev/null)" = gnome-control-c ] && echo ${d#/proc/}; done | tail -1; }
ms() { read a b </proc/uptime; echo $(( ${a%.*}*1000 + 10#${a#*.}*10 )) 2>/dev/null || awk '{printf "%d\n",$1*1000}' /proc/uptime; }
ask() { gdbus call --session --timeout 20 --dest org.gnome.Settings --object-path /org/gnome/Settings --method org.gtk.Actions.List >/dev/null 2>/tmp/ask.err || echo "NO ANSWER $(head -c 90 /tmp/ask.err)"; }
[ -z "$(pid)" ] && { gnome-control-center >/tmp/gcc.log 2>&1 & sleep 3; }
for p in $PAGES; do o=$(pid); a=$(awk '{printf "%d",$1*1000}' /proc/uptime); timeout 20 gnome-control-center $p >>/tmp/gcc.log 2>&1 & sleep .25; r=$(ask); b=$(awk '{printf "%d",$1*1000}' /proc/uptime); sleep .7; r2=$(ask); c=$(awk '{printf "%d",$1*1000}' /proc/uptime); n=$(pid)
 echo "$p: answers after $((b-a)) ms, then $((c-b-700)) ms $r $r2 $([ "$o" = "$n" ] || echo "CRASHED/CLOSED ($o -> $n)")"; [ -z "$n" ] && { gnome-control-center >>/tmp/gcc.log 2>&1 & sleep 3; }; done
S
chroot /nura su user -s /bin/sh -c "env $E PAGES='$*' sh /tmp/pages.sh"; dmesg | grep -iE "segfault|unhandled|trap" | tail -3
