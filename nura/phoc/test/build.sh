cd /src/phoc/test; P=/src/phoc/phoc-0.59.0/protocols; L=$(find /src/phoc/phoc-0.59.0 -name "wlr-layer-shell-unstable-v1.xml" | head -1); X=$(find /usr/share/wayland-protocols -name xdg-shell.xml)
C=$(find /src/phoc/phoc-0.59.0 -name "wlr-screencopy-unstable-v1.xml" | head -1)
T=$(find /src/phoc/phoc-0.59.0 -name "wlr-foreign-toplevel-management-unstable-v1.xml" | head -1)
for a in "top $T" "copy $C" "layer $L" "private $P/phosh-private.xml" "xdg $X"; do set -- $a; wayland-scanner client-header $2 $1.h; wayland-scanner private-code $2 $1.c; done
gcc -O2 -w -o shell shell.c layer.c private.c xdg.c copy.c top.c -lwayland-client && ls -la shell
