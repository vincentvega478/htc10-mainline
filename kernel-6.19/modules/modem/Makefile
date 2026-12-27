# The modem processor (GPS) for the running test 14: ./alp.sh 'make -s -C /src/mainline O=/src/mainline-out15 ARCH=arm64 M=/src/modem KBUILD_MODPOST_WARN=1 modules'
obj-m := htcsmem.o qcom-q6v5-mss.o
qcom-q6v5-mss-y := mss.o
CFLAGS_mss.o := -I$(srctree)/drivers/remoteproc
