# checksums of every partition except p63, and of the partition table; p62 at the same time as all the others
sha256sum < /dev/mmcblk0p62 | cut -c1-64 | sed 's/^/mmcblk0p62 /' > /run/a62 &
for p in /sys/class/block/mmcblk0p*; do b=$(basename $p); case $b in mmcblk0p62|mmcblk0p63) ;; *) echo "$b $(sha256sum < /dev/$b | cut -c1-64)";; esac; done; echo "table $(head -c 17408 /dev/mmcblk0 | sha256sum | cut -c1-64)"
wait; cat /run/a62; rm /run/a62; echo END
