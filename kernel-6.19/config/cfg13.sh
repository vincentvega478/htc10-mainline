set -e
sh /src/mainline/cfg12.sh >/dev/null
c="scripts/config --file /src/mainline-out/.config"
# Processor speed: the framework is built in; everything that touches the clocks is a module, loaded by hand after the start.
$c -e CPU_FREQ -e CPU_FREQ_STAT -e CPU_FREQ_GOV_SCHEDUTIL -e CPU_FREQ_GOV_USERSPACE -e CPU_FREQ_GOV_PERFORMANCE -e CPU_FREQ_GOV_POWERSAVE -e CPU_FREQ_DEFAULT_GOV_POWERSAVE -d CPU_FREQ_DEFAULT_GOV_SCHEDUTIL -d CPU_FREQ_DEFAULT_GOV_PERFORMANCE
$c -m CPUFREQ_DT -m ARM_QCOM_CPUFREQ_NVMEM -m QCOM_CLK_APCC_MSM8996 -d ARM_QCOM_CPUFREQ_HW -d CPUFREQ_DT_PLATDEV
$c --set-str LOCALVERSION -htc10-test13
make O=/src/mainline-out ARCH=arm64 olddefconfig >/dev/null
grep -E "CPU_?FREQ|KRYO_L2|APCC_MSM8996|INTERCONNECT_CLK|LOCALVERSION=|RMI4_F34|CPU_THERMAL|CONFIG_NVMEM_QCOM_QFPROM|QCOM_SMEM=" /src/mainline-out/.config
