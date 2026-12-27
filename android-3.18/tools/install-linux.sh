#!/bin/bash
# Install Linux on the HTC 10 in stages: install-linux.sh recovery | system | start | boot   (in this order)
#  recovery  our start-up image goes to recovery, then the phone restarts through Android into it (rescue mode)
#  system    Linux replaces the Android system partition (user data is not touched)
#  start     Linux starts from the phone's storage, while Android's boot partition is still in place
#  boot      only after that worked: our start-up image replaces Android's boot partition; then restart
. ~/htc10-linux/lib-write.sh; (cd images && sha256sum -c linux-SHA256SUMS) || exit 1; waitlinux 5 && right_phone || exit 1
rescue() { phone 'cat /run/rescue 2>/dev/null' 1 | grep -q .; }
case "$1" in
recovery) put images/linux-boot.img recovery || exit 1; echo "restarting through Android..."; phone 'sync; (sleep 1; reboot -f) >/dev/null 2>&1 &' 1 >/dev/null
  for i in $(seq 90); do adb devices | grep -q "$SER.*device" && break; sleep 1; done; timeout 60 adb -s $SER shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done' ; timeout 10 adb -s $SER reboot recovery || { echo "Android did not answer; choose BOOT TO RECOVERY MODE by hand"; exit 1; }
  sleep 10; waitlinux 60 && phone 'cat /run/rescue; cat /proc/version' 1;;
system) rescue || { echo "the phone is not in rescue mode"; exit 1; }; put images/linux-system.img system;;
start) rescue || { echo "the phone is not in rescue mode"; exit 1; }; phone 'touch /run/go' 1 >/dev/null; sleep 15; waitlinux 60 && phone 'cat /etc/htc10-installed; grep " / " /proc/mounts; cat /run/boot.log /run/desktop.log; cat /var/lib/start-tries' 2;;
boot) phone 'cat /etc/htc10-installed && cat /proc/1/comm' 1 | grep -q '^init' || { echo "Linux is not running from storage yet"; exit 1; }; put images/linux-boot.img boot || exit 1; phone '(sleep 1; reboot) >/dev/null 2>&1 &' 1 >/dev/null; sleep 15; waitlinux 90 && phone 'uptime; cat /etc/htc10-installed; cat /var/lib/start-tries' 1;;
*) sed -n 2,6p "$0"; exit 2;; esac
