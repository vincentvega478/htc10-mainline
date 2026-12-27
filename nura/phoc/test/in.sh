#!/bin/sh
# runs inside phoc (headless, 1440x2560, scale 3.5): turns the picture while the only layer client is frozen, takes pictures on the way
cd /src/phoc/test; export O=$(wlr-randr | head -1 | cut -d" " -f1)
./shell & B=$!; sleep 1.5
s() { grim -t ppm $1.ppm; }
t() { wlr-randr --output $O --transform $1; }
s 1-before; kill -STOP $B; t 90; sleep .4; s 2-covered; sleep .3; s 3-still; kill -CONT $B; sleep .06; s 4-fading; sleep .8; s 5-turned
kill -STOP $B; t normal; sleep .3; s 6-covered-back; kill -CONT $B; sleep 1; s 7-back
# no answer for more than 3 s: the cover must go away by itself
kill -STOP $B; t 90; sleep 3.6; s 8-after-limit; kill -CONT $B; sleep .5
# three quick turns
t normal; t 90; t normal; sleep 1; s 9-quick
# off and on together with a turn: black instead of the old picture
wlr-randr --output $O --off; sleep .3; kill -STOP $B; wlr-randr --output $O --on; t 90; sleep .2; s 10-after-off; kill -CONT $B; sleep 1; s 11-end
wlr-randr | grep -E "Transform|Scale"; kill $B; kill $PPID 2>/dev/null
