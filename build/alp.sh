#!/bin/bash
# Run a command as root inside the local Alpine build folder: alp.sh 'cmd'
W=~/htc10-linux; exec bwrap --bind $W/alpine / --dev /dev --proc /proc --tmpfs /tmp --bind $W/src /src --ro-bind /etc/resolv.conf /etc/resolv.conf --unshare-user --uid 0 --gid 0 --unshare-pid --die-with-parent --clearenv --setenv PATH /usr/sbin:/usr/bin:/sbin:/bin --setenv HOME /root --setenv LC_ALL C.UTF-8 /bin/sh -c "$1"
