# Helpers for writing whole partitions of the phone over USB. Used by install-linux.sh and restore-android.sh.
cd ~/htc10-linux; SER=${SER:?the phone's serial (fastboot devices)}; phone() { PHONE=172.16.42.1 timeout $(( $2 + 20 )) python3 -I phone-sh.py "$1" "$2"; }
waitlinux() { for i in $(seq ${1:-60}); do ping -c 1 -W 1 172.16.42.1 >/dev/null 2>&1 && nc -z -w 2 172.16.42.1 23 && { sleep 1; return 0; }; sleep 1; done; echo "the phone did not come back over USB"; return 1; }
right_phone() { phone 'grep -o "androidboot.serialno=[A-Z0-9]*" /proc/cmdline' 1 | grep -q "=$SER\$" || { echo "this is not the expected phone; stopping"; return 1; }; }
# put <image file> <partition name>: write it, then read the partition back and compare checksums
put() {
  local size want got dev; case "$2" in boot|system|recovery) ;; *) echo "refusing to write partition '$2'"; return 1;; esac
  size=$(stat -c %s "$1"); want=$(sha256sum < "$1" | cut -c1-64)
  dev=$(phone "mdev -s 2>/dev/null; for x in /sys/block/mmcblk0/mmcblk0p*; do grep -qx PARTNAME=$2 \$x/uevent && [ \$((\$(cat \$x/size)*512)) -ge $size ] && ! grep -q \"^/dev/\${x##*/} \" /proc/mounts && echo \"DEV=\${x##*/}=\"; done" 2 | grep -o 'DEV=mmcblk0p[0-9]*=' | cut -d= -f2)
  [ -n "$dev" ] || { echo "partition $2 not found, too small, or in use"; return 1; }
  echo "writing $(basename "$1") to $2 ($dev)..."
  phone "(nc -l -p 5000 | gzip -dc | dd of=/dev/$dev bs=1048576 2>/run/dd.log; sync; echo finished >> /run/dd.log) >/dev/null 2>&1 &" 2 >/dev/null; sleep 1
  gzip -1c "$1" | nc -N -w 120 172.16.42.1 5000
  for i in $(seq 40); do phone 'tail -1 /run/dd.log' 1 | grep -q finished && break; sleep 2; done
  phone "echo 3 > /proc/sys/vm/drop_caches; (head -c $size /dev/$dev | sha256sum > /run/sum) >/dev/null 2>&1 &" 1 >/dev/null
  for i in $(seq 60); do got=$(phone 'cat /run/sum' 1 | grep -oE '[0-9a-f]{64}'); [ -n "$got" ] && break; sleep 2; done; phone 'rm -f /run/sum' 1 >/dev/null
  [ "$got" = "$want" ] && echo "$2: written and read back correctly" || { echo "$2: CHECK FAILED (wanted $want, got ${got:-nothing})"; return 1; }
}
