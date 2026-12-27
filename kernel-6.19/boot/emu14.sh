#!/bin/bash
# Test 14 in the emulator, with made-up private files added in the same way as on the phone.
cd ~/htc10-linux; rm -rf /tmp/pv; mkdir -p /tmp/pv/etc/dropbear /tmp/pv/root; echo x > /tmp/pv/etc/wpa.conf; echo x > /tmp/pv/etc/dropbear/host.key; echo "export X=1" > /tmp/pv/root/.claude-pass; echo "2026-12-24 12:00:00" > /tmp/pv/etc/build-date
r=$(stat -c %s mainline/ramdisk14.gz); { cat mainline/ramdisk14.gz; head -c $(( (4-r%4)%4 )) /dev/zero; (cd /tmp/pv && find . | cpio -o -H newc 2>/dev/null | gzip -9); head -c 777 /dev/zero; } > src/qt/rd.gz
cp src/mainline-out/arch/arm64/boot/Image src/qt/Image; printf "\x00\x00\x08\x00\x00\x00\x00\x00" | dd of=src/qt/Image bs=1 seek=8 conv=notrunc 2>/dev/null
./alp.sh "timeout 66 qemu-system-aarch64 -M virt,gic-version=2 -cpu cortex-a57 -smp 4 -m 2048 -nographic -no-reboot -nic none -kernel /src/qt/Image -initrd /src/qt/rd.gz -append \"nokaslr clk_ignore_unused pd_ignore_unused regulator_ignore_unused fw_devlink=permissive panic=10 ignore_loglevel printk.devkmsg=on initcall_debug log_buf_len=2M pcie_aspm=off maxcpus=2 console=ttyAMA0\"" > mainline/qemu14.log 2>&1 </dev/null
grep -aE "Linux version|htc10:|WARNING|BUG:|Oops|Kernel panic|initramfs|nknown symbol" mainline/qemu14.log | cut -c1-130
