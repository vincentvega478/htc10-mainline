#!/bin/bash
# build.sh: our phoc (old and new picture turn together instead of a black screen, turn.c). Runs on the Pi, about 4 min. Result: src/phoc/phoc-0.59.0-r0 -> phone: /nura/htc10/driver/ (the name must be
# the version of the package installed in Nura; with another version nura-start uses the original). Test without a screen: ./alp.sh 'sh /src/phoc/test/build.sh; sh /src/phoc/test/run.sh /src/phoc/build/src/phoc', then test/look.py
cd ~/htc10-linux/src/phoc || exit 1; V=0.59.0; S=da310971e1fc24e20433e7392e63d436b6acf3d87d9fa9857e1a9acd99abaf58b91f2bdfa7e48d8aa2a51b3a39c795d538e9fe1610b4abcaf6855d5aaa67c954
[ -s phoc.tar.gz ] || curl -sSfL -o phoc.tar.gz https://sources.phosh.mobi/releases/phoc/phoc-$V.tar.xz; [ "$(sha512sum phoc.tar.gz | cut -c1-128)" = $S ] || { echo "wrong checksum"; exit 1; }
[ -d phoc-$V ] || { tar -xf phoc.tar.gz; P=phoc-$V/subprojects/packagefiles/wlroots # patches as in Alpine's recipe
 for p in $P/text-input-v2/000[1-4]-*.patch $P/0001-Revert-*.patch; do patch -Np1 -d phoc-$V/subprojects/wlroots-0.20.x < $p || exit 1; done; python3 -I patch.py phoc-$V || exit 1; }
~/htc10-linux/alp.sh "cd /src/phoc/phoc-$V && { [ -d ../build ] || meson setup --buildtype=release -Db_lto=true -Dembed-wlroots=enabled -Dman=false -Dtests=false --default-library=static --prefix=/usr --sysconfdir=/etc --localstatedir=/var /src/phoc/build; } && ninja -C /src/phoc/build && strip -o /src/phoc/phoc-$V-r0 /src/phoc/build/src/phoc"
