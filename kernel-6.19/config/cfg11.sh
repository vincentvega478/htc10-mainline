set -e
sh /src/mainline/cfg5.sh >/dev/null
c="scripts/config --file /src/mainline-out/.config"
# Touch: only what the S3708AR needs. F34 can rewrite the chip's firmware: it must stay off.
for x in RMI4_F34 RMI4_F03 RMI4_F30 RMI4_F3A RMI4_F54 RMI4_F55 RMI4_SPI RMI4_SMB; do $c -d $x; done
$c -e RMI4_CORE -m RMI4_I2C -e RMI4_F11 -e RMI4_F12
$c --set-str LOCALVERSION -htc10-test11
# Internal storage as modules, loaded by hand; the PCI one is only for the emulator.
$c -m MMC_BLOCK -m MMC_SDHCI_MSM -m MMC_SDHCI_PCI -m PCI_HOST_GENERIC -d MMC_CRYPTO
make O=/src/mainline-out ARCH=arm64 olddefconfig >/dev/null
grep -E "RMI4|LOCALVERSION=|I2C_QUP" /src/mainline-out/.config
grep -E "^CONFIG_(MMC_BLOCK|MMC_SDHCI|EXT4_FS|MMC_CRYPTO|QCOM_INLINE)" /src/mainline-out/.config
