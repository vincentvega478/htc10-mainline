# drv.sh VARIANT...: Settings with shaderlog, eight pages; o = original driver, n = ours, x = ours with the old behaviour
k() { for p in $(pidof gnome-control-center); do kill $p; done; sleep .4; }
mountpoint -q /nura/sys/kernel/debug || mount --bind /sys/kernel/debug /nura/sys/kernel/debug; cp /nura/htc10/open-cost.py /nura/tmp/; chmod 755 /nura/tmp/*.so
for v in $*; do k; case $v in o*) e=;; n*) e="LD_LIBRARY_PATH=/tmp/mesa-test";; x*) e="LD_LIBRARY_PATH=/tmp/mesa-test FD_NO_LINK_FINALIZE=1";; esac
chroot /nura su user -s /bin/sh -c ". /tmp/env.sh; export $e A=1; LD_PRELOAD=/tmp/sl-plain.so:/tmp/shaderlog.so exec /usr/bin/gnome-control-center" >/dev/null 2>/run/sh.txt & sleep 3.2; q=$(pidof gnome-control-center | cut -d" " -f1)
echo "== $v: driver $(awk '/libgallium/{print $6; exit}' /proc/$q/maps)"; chroot /nura python3 /tmp/open-cost.py 1 Displays Multitasking Apps Power Sound Appearance | tail -1
awk '/^SH.*link/{for(i=1;i<=NF;i++) if($i=="link") {t+=$(i+1); if($(i+1)>m) m=$(i+1); if($(i+1)>8) b++}; n++} END{printf "   %d programs, %.0f ms together, longest %.1f ms, %d longer than 8 ms\n",n,t,m,b}' /run/sh.txt; grep -iE "mesa|error|libGL" /run/sh.txt | grep -v GDBus | head -3; done; k
