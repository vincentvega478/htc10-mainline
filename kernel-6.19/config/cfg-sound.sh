# Sound as modules for the RUNNING test 14 (same version string, nothing built in changes). Own output folder. Run inside alp.sh.
set -e
cd /src/mainline; O=/src/mainline-out15; c="scripts/config --file $O/.config"
$c -m SOUND -m SND -m SND_SOC -m SND_SOC_QCOM -m SND_SOC_MSM8996 -m SND_SOC_WCD9335 -m SLIMBUS -m SLIM_QCOM_NGD_CTRL -m REMOTEPROC -m QCOM_Q6V5_PAS -m QCOM_SYSMON -m QCOM_PD_MAPPER -d REMOTEPROC_CDEV -d SND_DRIVERS -d SND_PCI -d SND_USB -d SND_SPI -d SND_OSSEMUL -d SND_SEQUENCER -d SND_SUPPORT_OLD_API -e SND_VERBOSE_PROCFS -e SND_CTL_FAST_LOOKUP
make O=$O ARCH=arm64 olddefconfig >/dev/null
diff /src/mainline-out/.config $O/.config | grep '^[<>]' | grep -vE "is not set$" | head -80
