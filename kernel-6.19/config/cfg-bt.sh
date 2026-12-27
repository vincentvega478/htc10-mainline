# Bluetooth (and Bluetooth keyboards/mice) as modules for the RUNNING test 14. Same output folder as sound and cameras. Run inside alp.sh.
set -e
cd /src/mainline; O=/src/mainline-out15; c="scripts/config --file $O/.config"
cp $O/.config /tmp/before
$c -m BT -e BT_BREDR -m BT_RFCOMM -e BT_RFCOMM_TTY -m BT_BNEP -e BT_BNEP_MC_FILTER -e BT_BNEP_PROTO_FILTER -m BT_HIDP -e BT_LE -d BT_LE_L2CAP_ECRED -d BT_DEBUGFS -d BT_MSFTEXT -d BT_AOSPEXT \
   -m BT_HCIUART -e BT_HCIUART_BCM -d BT_HCIUART_H4 -d BT_HCIBTUSB -e HID_SUPPORT -m HID -m HID_GENERIC -m UHID -e HIDRAW
make O=$O ARCH=arm64 olddefconfig >/dev/null
diff /tmp/before $O/.config | grep '^[<>]' | grep -vE "is not set$" || true
