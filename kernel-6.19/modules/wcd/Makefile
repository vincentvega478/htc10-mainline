# Sound chip WCD9335 (microphones, headphone jack) for the running test 14:
# ./alp.sh 'make -s -C /src/mainline O=/src/mainline-out15 ARCH=arm64 M=/src/wcd modules'
S := $(srctree)
obj-m := regmap-irq.o slim-qcom-ngd-ctrl.o snd-soc-wcd9335.o
slim-qcom-ngd-ctrl-y := ngd.o
snd-soc-wcd9335-y := wcd9335.o
CFLAGS_regmap-irq.o := -I$(S)/drivers/base/regmap
CFLAGS_ngd.o := -I$(S)/drivers/slimbus
ccflags-y += -I$(S)/sound/soc/codecs
