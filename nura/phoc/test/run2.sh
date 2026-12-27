#!/bin/sh
# run.sh PHOC: the turning test on the Pi, without a screen
cd /src/phoc/test; export HOME=/tmp XDG_RUNTIME_DIR=/tmp/rt; mkdir -m 700 -p $XDG_RUNTIME_DIR; printf '[core]\nxwayland=false\n[output:HEADLESS-1]\nmode = 1440x2560\nscale = 3.5\n' > /tmp/phoc.ini
export GSETTINGS_SCHEMA_DIR=/src/phoc/test/schemas WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 GSETTINGS_BACKEND=memory G_MESSAGES_DEBUG=
timeout 40 dbus-run-session -- $1 -S -C /tmp/phoc.ini -E /src/phoc/test/in2.sh > run.log 2>&1; echo "ended with $?"; grep -vE "^$" run.log | tail -${2:-12}
