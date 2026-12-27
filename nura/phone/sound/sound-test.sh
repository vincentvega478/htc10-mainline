#!/bin/sh
# Reload the amplifier + card and play a quiet tone while reading the amplifier's state: sound-test.sh [reload] [AMPLITUDE] [SECONDS]
cd /nura/htc10/sound; [ "$1" = reload ] && { shift; echo soc@0:htc10-sound > /sys/bus/platform/drivers/htc-pme-sound/unbind; sleep 1; rmmod snd_soc_htc_pme snd_soc_htc_tfa9888; insmod ko/snd_soc_htc_tfa9888.ko; insmod ko/snd_soc_htc_pme.ko; sleep 2; }
A=${1:-0.018}; S=${2:-4}; cat /proc/asound/cards | head -1; L=$(dmesg | wc -l)
chroot /nura amixer -q -c0 cset name="QUAT_MI2S_RX Audio Mixer MultiMedia1" 1; chroot /nura amixer -q -c0 cset name="QUAT_MI2S_RX Audio Mixer MultiMedia2" 1
chroot /nura python3 -I -c "
import struct,math
N=48000*$S
d=b''.join(struct.pack('<hh',v,v) for v in (int(32767*$A*min(1,i/4800,(N-i)/4800)*math.sin(2*math.pi*660*i/48000)) for i in range(N))); open('/tmp/tone.raw','wb').write(d)"
chroot /nura timeout $((S+6)) aplay -q -D hw:0,0 -f S16_LE -r 48000 -c 2 -t raw /tmp/tone.raw &
i=0; while [ $i -le $S ]; do sleep 1; cat /sys/bus/i2c/devices/1-0034/status; i=$((i+1)); done; wait; echo "after: $(cat /sys/bus/i2c/devices/1-0034/status)"
dmesg | tail -n +$((L+1)) | grep -vE "initcall|calling |temp-alarm" | cut -c1-200 | tail -15
