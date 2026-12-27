# Camera as modules for the RUNNING test 14 (after cfg-sound.sh, same output folder; nothing built in changes). Run inside alp.sh.
set -e
cd /src/mainline; O=/src/mainline-out15; c="scripts/config --file $O/.config"; cp $O/.config $O/.config.before-camera
$c -m MEDIA_SUPPORT -e MEDIA_SUPPORT_FILTER -d MEDIA_SUBDRV_AUTOSELECT -e MEDIA_CAMERA_SUPPORT -e MEDIA_PLATFORM_SUPPORT -d MEDIA_ANALOG_TV_SUPPORT -d MEDIA_DIGITAL_TV_SUPPORT -d MEDIA_RADIO_SUPPORT -d MEDIA_SDR_SUPPORT -d MEDIA_TEST_SUPPORT -d MEDIA_USB_SUPPORT -d MEDIA_PCI_SUPPORT -e V4L_PLATFORM_DRIVERS -m VIDEO_QCOM_CAMSS -d VIDEO_QCOM_VENUS -d VIDEO_QCOM_IRIS -e VIDEO_CAMERA_SENSOR -m V4L2_CCI_I2C -m VIDEO_IMX258 -m I2C_QCOM_CCI -d MEDIA_TUNER -d RC_CORE -d MEDIA_CEC_SUPPORT
make O=$O ARCH=arm64 olddefconfig >/dev/null
diff $O/.config.before-camera $O/.config | grep '^[<>]' | grep -vE "is not set$" | head -80
