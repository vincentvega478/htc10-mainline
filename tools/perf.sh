# usage: perf.sh SECONDS_OF_SAMPLING ; profiles the phone during a transfer to the phone, then from it
T="ssh -T -i $HOME/.ssh/htc10 -p 2222 -o BatchMode=yes -o ConnectTimeout=8 root@nura.local"; cd ~/htc10-linux/src/wifi
$T 'cp /bin/busybox /tmp/pf/usr/bin/busybox 2>/dev/null; ln -sf busybox /tmp/pf/usr/bin/sleep; for p in $(pidof spd); do kill $p; done; sleep 1; (setsid /tmp/spd 25 >/dev/null 2>&1 </dev/null &)'
sleep 1; timeout 15 python3 -I speed.py nura.local 5 1 &
timeout 45 $T 'sleep 1; P="timeout 20 chroot /tmp/pf /usr/bin/perf"; $P record -a -g -F 499 -o /tmp/p.data -- sleep 3 </dev/null 2>&1 | tail -1; $P report -i /tmp/p.data --no-children -g none --stdio </dev/null 2>/dev/null | grep -vE "^#|^$" | head -22 | cut -c1-110; echo ===; $P report -i /tmp/p.data --no-children -g caller,2,callee --max-stack 12 --stdio </dev/null 2>/dev/null | grep -vE "^#|^$" | grep -v swapper | head -70 | cut -c1-100'; wait
