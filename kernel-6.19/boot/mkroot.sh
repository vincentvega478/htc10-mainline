# Build the base of the memory-only system for the 6.19 test (no secrets in here).
set -e; R=/src/rootfs; rm -rf $R; mkdir -p $R/etc/apk; cp -r /etc/apk/keys $R/etc/apk/; cp /etc/apk/repositories $R/etc/apk/
apk add -q --root $R --initdb --no-scripts --no-cache --keys-dir /etc/apk/keys --repositories-file /etc/apk/repositories alpine-baselayout-data musl busybox bash curl ca-certificates-bundle wpa_supplicant dropbear dropbear-scp openssh-sftp-server zstd ncurses-terminfo-base kmod busybox-extras 2>&1 | tail -3 || true
cd $R; ls sbin/wpa_supplicant usr/sbin/dropbear usr/bin/curl bin/bash usr/bin/zstd bin/busybox lib/ld-musl-aarch64.so.1 2>&1
rm -rf usr/share/man usr/share/doc var/cache/apk/* lib/apk etc/apk usr/lib/engines-3 usr/lib/ossl-modules sbin/eapol_test usr/share/apk usr/share/zsh
for b in sbin/wpa_supplicant usr/bin/curl usr/sbin/dropbear bin/bash usr/bin/zstd usr/lib/ssh/sftp-server; do f=$(find . -path "./$b" | head -1); [ -n "$f" ] || { echo "missing $b"; continue; }; for l in $(ldd $f 2>/dev/null | awk '{print $3}' | grep ^/ | sort -u); do [ -e "$R$l" ] || echo "missing library $l for $b"; done; done
du -sk . | cut -f1; tar cf - . | gzip -9 | wc -c; du -ak . | sort -rn | sed -n 2,22p | tr '\n' ';'
