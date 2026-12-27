#!/bin/bash
# Start the current test kernel + start-up system in the emulator (automatic restart after 20 s).
cd ~/htc10-linux; rm -rf /tmp/rq; cp -r mainline/rd /tmp/rq; sed -i "s/-lt 900/-lt 20/; s/-lt 30 \]; do u=/-lt 5 ]; do u=/" /tmp/rq/init; (cd /tmp/rq && find . | cpio -o -H newc -R 0:0 2>/dev/null | gzip -1) > src/qt/rd.gz
./alp.sh "timeout 60 qemu-system-aarch64 -M virt,gic-version=2 -cpu cortex-a57 -smp 4 -m 2048 -nographic -no-reboot -kernel /src/qt/Image -initrd /src/qt/rd.gz -append \"nokaslr clk_ignore_unused pd_ignore_unused regulator_ignore_unused fw_devlink=permissive panic=10 ignore_loglevel printk.devkmsg=on initcall_debug log_buf_len=2M console=ttyAMA0\"" > mainline/qemu2.log 2>&1 </dev/null
grep -aE "Linux version|htc10:|WARNING|BUG|Oops|panic|reboot:" mainline/qemu2.log | cut -c1-120; echo "log size: $(wc -c < mainline/qemu2.log)"; grep -ac "really_probe\|probing driver\|calling " mainline/qemu2.log
