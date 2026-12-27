set -e
sh /src/mainline/cfg5.sh >/dev/null
c="scripts/config --file /src/mainline-out/.config"
# Touch: only what the S3708AR needs. F34 can rewrite the chip's firmware: it must stay off.
for x in RMI4_F34 RMI4_F03 RMI4_F30 RMI4_F3A RMI4_F54 RMI4_F55 RMI4_SPI RMI4_SMB; do $c -d $x; done
$c -e RMI4_CORE -m RMI4_I2C -e RMI4_F11 -e RMI4_F12
$c --set-str LOCALVERSION -htc10-test10
make O=/src/mainline-out ARCH=arm64 olddefconfig >/dev/null
grep -E "RMI4|LOCALVERSION=|I2C_QUP" /src/mainline-out/.config
