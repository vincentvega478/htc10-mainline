#!/bin/sh
# the same with a lock screen on top: must be black, not the old picture
cd /src/phoc/test; export O=$(wlr-randr | head -1 | cut -d" " -f1); ./shell & B=$!; sleep 1; ./shell "phosh lockscreen" & L=$!; sleep 1
grim -t ppm 1-locked.ppm; kill -STOP $B; wlr-randr --output $O --transform 90; sleep .3; grim -t ppm 2-locked-turned.ppm; kill -CONT $B; sleep .8; grim -t ppm 3-locked-after.ppm; kill $L $B; kill $PPID
