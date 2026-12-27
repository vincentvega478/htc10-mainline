#!/bin/sh
# Builds htccam.ko for test 14 and puts it on the phone (loaded there by hand or by camera-start).
cd "$(dirname "$0")/../.." && ./alp.sh 'cd /src/mainline && make O=/src/mainline-out15 ARCH=arm64 -j4 KBUILD_MODPOST_WARN=1 M=/src/camera modules 2>&1 | grep -vE "directory|^  (CC|LD|MODPOST)"'
cp src/camera/htccam.ko /tmp/htccam.ko.$$ && strip -g /tmp/htccam.ko.$$ && ssh htc10-test 'cat > /nura/htc10/camera/ko/htccam.ko; sync; ls -la /nura/htc10/camera/ko/htccam.ko' < /tmp/htccam.ko.$$; rm -f /tmp/htccam.ko.$$
