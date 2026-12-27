#!/bin/bash
# run a command inside the Nura folder on the Pi (no real root)
R=~/htc10-linux/src/nura/root; exec bwrap --bind $R / --dev /dev --proc /proc --ro-bind /sys /sys --tmpfs /tmp --tmpfs /run --bind ~/htc10-linux/src/nura/out /mnt --unshare-user --uid 0 --gid 0 --unshare-pid --unshare-net --die-with-parent --clearenv --setenv PATH /usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin --setenv HOME /root --setenv LANG C.UTF-8 /bin/sh -c "$1"
