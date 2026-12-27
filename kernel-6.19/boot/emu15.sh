#!/bin/bash
# Main 1 in the emulator, with a pretend storage (RAM disk or folder) and pretend Nura parts. emu15.sh CASE SECONDS: ok = start, then a program asks for a restart; loop = three failed starts before.
cd ~/htc10-linux; P=$(mktemp -d "${TMPDIR:-/tmp}/emu15-XXXX"); N=0; [ $1 = loop ] && N=3; mkdir -p $P/etc/dropbear $P/usr/local/bin $P/t; echo x > $P/etc/wpa.conf; echo x > $P/etc/dropbear/host.key; echo "2026-12-25 12:00:00" > $P/etc/build-date
cat > $P/usr/local/bin/storage-on <<E
#!/bin/sh
D=/dev/ram0; [ -b \$D ] || { dd if=/dev/zero of=/tmp/disk bs=1M count=32 2>/dev/null; losetup /dev/loop0 /tmp/disk; D=/dev/loop0; }
mke2fs -q -t ext4 -L NURA-HTC10 \$D; mkdir -p /mm; mount -t ext4 \$D /mm; mkdir -p /mm/htc10; [ $N = 0 ] || echo $N > /mm/htc10/start-count
cp /t/* /mm/htc10/; umount /mm; ln -s \$D /dev/mmcblk0p63
E
cat > $P/usr/local/bin/storage-write <<'E'
#!/bin/sh
echo "<5>htc10: stub: storage-write $1" > /dev/kmsg
E
cat > $P/t/start <<'E'
#!/bin/sh
s() { echo "<5>htc10: stub: $*" > /dev/kmsg; }
s "count is $(cat /nura/htc10/start-count)"; mkdir -p /nura/proc; mount -t proc proc /nura/proc
setsid /nura/htc10/phoc >/dev/null 2>&1 </dev/null &
(sleep 66; s "count file after a minute: $(cat /nura/htc10/start-count 2>/dev/null || echo gone), log kept: $(wc -l < /nura/htc10/log) lines"; reboot) >/dev/null 2>&1 </dev/null &
E
printf '#!/bin/sh\nsleep 1000\n' > $P/t/phoc
printf '#!/bin/sh\necho "<5>htc10: stub: nura-stop" > /dev/kmsg; kill $(pidof phoc)\n' > $P/t/nura-stop
printf '#!/bin/sh\necho $$ > /run/logkeep.pid; exec cat /dev/kmsg > /nura/htc10/log\n' > $P/t/logkeep
chmod 755 $P/usr/local/bin/* $P/t/*
r=$(stat -c %s mainline/ramdisk15.gz); { cat mainline/ramdisk15.gz; head -c $(( (4-r%4)%4 )) /dev/zero; (cd $P && find . | cpio -o -H newc 2>/dev/null | gzip -9); head -c 777 /dev/zero; } > src/qt/m1/rd-$1.gz
./alp.sh "timeout $2 qemu-system-aarch64 -M virt,gic-version=2 -cpu cortex-a57 -smp 2 -m 1024 -nographic -no-reboot -nic none -kernel /src/qt/m1/Image -initrd /src/qt/m1/rd-$1.gz -append \"nokaslr clk_ignore_unused pd_ignore_unused regulator_ignore_unused fw_devlink=permissive panic=10 ignore_loglevel printk.devkmsg=on log_buf_len=2M pcie_aspm=off maxcpus=2 console=ttyAMA0\"" > mainline/qemu15-$1.log 2>&1 </dev/null; echo "=== $1: emulator ended with $? (124 = time up, 0 = restarted)"
grep -aE "htc10:|BUG:|Oops|Kernel panic|nknown symbol|reboot:|WARNING" mainline/qemu15-$1.log | grep -v "loading\|loaded" | cut -c1-140
