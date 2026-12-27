#!/bin/sh
cd /src/phoc/test; O=$(wlr-randr | head -1 | cut -d" " -f1); ./shell & B=$!; sleep .7; [ -n "$TURNS" ] && for t in 90 normal; do wlr-randr --output $O --transform $t; sleep .7; done; kill $B; kill $PPID; sleep .3
