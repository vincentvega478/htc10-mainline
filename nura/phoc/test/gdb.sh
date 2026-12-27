cd /src/phoc/test; export HOME=/tmp XDG_RUNTIME_DIR=/tmp/rt GSETTINGS_SCHEMA_DIR=/src/phoc/test/schemas WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 GSETTINGS_BACKEND=memory; mkdir -m 700 -p $XDG_RUNTIME_DIR
printf '[core]\nxwayland=false\n[output:HEADLESS-1]\nmode = 1440x2560\nscale = 3.5\n' > /tmp/phoc.ini
timeout 40 dbus-run-session -- gdb -q -batch -ex "handle SIGUSR1 SIGTERM SIGPIPE nostop noprint pass" -ex run -ex bt -ex "info registers x0 x1 pc" --args $1 -S -C /tmp/phoc.ini -E /src/phoc/test/in3.sh 2>&1 | grep -vE "^\[|warning|debuginfo" | tail -30
