#!/bin/bash
# Print the phone's address: 172.16.42.1 if reachable, else its IPv6 link-local address.
timeout 2 ping -c1 -W1 172.16.42.1 >/dev/null 2>&1 && ip route get 172.16.42.1 | grep -q enx && { echo 172.16.42.1; exit 0; }
for n in /sys/class/net/*; do
  [ "$(basename "$(readlink -f $n/device/driver 2>/dev/null)")" = rndis_host ] || continue; i=${n##*/}
  own=$(ip -6 -br addr show dev $i scope link | grep -oE 'fe80::[0-9a-f:]+' | head -1); [ -n "$own" ] || continue
  a=$(ping -6 -c2 -W1 ff02::1%$i 2>/dev/null | grep -oE 'fe80::[0-9a-f:]+' | sed 's/:$//' | grep -vx "$own" | sort -u | head -1)
  [ -n "$a" ] && { echo "$a%$i"; exit 0; }
done; exit 1
