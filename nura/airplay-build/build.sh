#!/bin/bash
# AirPlay 2 receiver for Nura: shairport-sync 5.9 and nqptp 1.2.9 from github.com/mikebrady (tarballs here), built in the Alpine 3.25 chroot (alp.sh).
# Build packages there: autoconf automake libtool pkgconf popt-dev libconfig-dev openssl-dev avahi-dev alsa-lib-dev pulseaudio-dev soxr-dev libplist-dev libplist-util libsodium-dev libgcrypt-dev ffmpeg-dev util-linux-dev glib-dev
# On the phone (Nura): avahi soxr libconfig libplist libuuid libdaemon. Settings and start: src/nura/phone/airplay, nura-start.
cd ~/htc10-linux && timeout 590 nice ./alp.sh 'cd /src/airplay/nqptp && autoreconf -fi && ./configure --prefix=/usr/local && make -j4 &&
cd /src/airplay/shairport-sync && autoreconf -fi && ./configure --prefix=/usr/local --sysconfdir=/usr/local/etc --with-alsa --with-pulseaudio --with-soxr --with-avahi --with-ssl=openssl --with-airplay-2 --with-mpris-interface --with-dbus-interface --with-metadata && make -j4 && ./shairport-sync -V' </dev/null
