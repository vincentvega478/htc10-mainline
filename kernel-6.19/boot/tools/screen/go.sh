#!/bin/bash
# Wait for the test system, start the log recorder, copy the new screen modules over, turn the screen on.
cd ~/htc10-linux/mainline; S="ssh -i $HOME/.ssh/htc10 -p 2222 -o BatchMode=yes -o ConnectTimeout=2 root@nura.local"; R=root@nura.local
for i in $(seq 1 ${1:-40}); do timeout 5 $S 'touch /run/stay; uname -r' 2>/dev/null && break; sleep 1; done; [ "$(timeout 5 $S uname -r)" = 6.19.5-htc10-test4 ] || { echo "test 4 not reachable"; exit 1; }
nohup $S 'cat /dev/kmsg' > test4-kmsg.txt 2>&1 < /dev/null & sleep 2
tar -C screen/kit -cf - . | $S 'mkdir -p /tmp/kit; tar -C /tmp/kit -xf -; D=/lib/modules/$(uname -r)/kernel/drivers/gpu/drm; cp /tmp/kit/msm.ko $D/msm/; cp /tmp/kit/panel*.ko $D/panel/; cp /tmp/kit/dcs /tmp/kit/peek /usr/local/bin/; sync; ls -la $D/msm $D/panel | grep ko'
bash s4.sh 'screen-on 1 2 3 4 5 2>&1 | grep -vE "loading|done"; screen-bars' 45 5
echo "== panel answers and errors"; grep -aE 'panel-htc|mipi-dsi|register 0|dsi_err|dsi_cmds|WARNING|timeout|imed out|rror' test4-kmsg.txt | sed -E 's/^[0-9]+,[0-9]+,([0-9]+),[^;]*;/\1 /' | cut -c1-160 | tail -25
