#!/bin/sh
# Run in the NORMAL system: list HTC's own voltage for every processor speed on this phone. Only the report's page number is written.
mountpoint -q /sys/kernel/debug || mount -t debugfs d /sys/kernel/debug
cd /sys/kernel/debug/cpr3-regulator || { echo "no report"; exit 1; }
for d in $(find . -type d -name corner | grep -iE 'apc|cbf|cluster|hmss'); do
 r=$(dirname $d); n=$(cat $r/corner_count 2>/dev/null); echo "== $r corners $n bin $(cat $r/speed_bin_fuse 2>/dev/null) rev $(cat $r/cpr_rev_fuse 2>/dev/null) ldo $(cat $r/ldo_mode 2>/dev/null)"
 old=$(cat $d/index); i=1; while [ $i -le ${n:-0} ]; do echo $i > $d/index; echo "$i $(cat $d/open_loop_volt) $(cat $d/ceiling_volt) $(cat $d/floor_volt) $(cat $d/last_volt)"; i=$((i+1)); done; echo $old > $d/index
done
for c in $(find . -maxdepth 1 -type d | tail -n +2); do echo "== $c $(for f in cpr_closed_loop_enable apm_threshold_volt aging_adj_volt; do [ -e $c/$f ] && echo "$f=$(cat $c/$f)"; done | tr '\n' ' ')"; done
