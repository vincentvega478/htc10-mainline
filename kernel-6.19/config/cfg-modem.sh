# The modem processor as a module for the RUNNING test 14. Same output folder as sound, cameras and Bluetooth. Run inside alp.sh.
set -e
cd /src/mainline; O=/src/mainline-out15; c="scripts/config --file $O/.config"
cp $O/.config /tmp/before
$c -m QCOM_Q6V5_MSS -m QCOM_RMTFS_MEM
make O=$O ARCH=arm64 olddefconfig >/dev/null
diff /tmp/before $O/.config | grep '^[<>]' | grep -vE "is not set$" || true
