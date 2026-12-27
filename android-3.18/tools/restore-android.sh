#!/bin/bash
# Put HTC's Android back: writes the backed-up boot and system partitions. Your Android data was never touched.
# The phone must be running our Linux and be plugged in by USB.
. ~/htc10-linux/lib-write.sh; B=~/htc10-backup-2026-12-23/full-chip/key-partitions
echo "checking the Android copies:"; (cd ~/htc10-linux && sha256sum -c images/android-SHA256SUMS) || { echo "the Android copies are damaged; nothing written"; exit 1; }
waitlinux 5 && right_phone || exit 1
if ! phone 'cat /run/rescue 2>/dev/null' 1 | grep -q .; then echo "restarting the phone into rescue mode..."; phone 'touch /var/lib/rescue-once; sync; (sleep 1; reboot) >/dev/null 2>&1 &' 1 >/dev/null; sleep 12; waitlinux 90 || exit 1; fi
put system.img system && put "$B/boot.img" boot || { echo "NOT finished: leave the phone on and run this again"; exit 1; }
echo "Android is back. Restarting the phone..."; phone '(sleep 1; reboot -f) >/dev/null 2>&1 &' 1 >/dev/null
