# ui.sh "tap X Y" "swipe X1 Y1 X2 Y2 MS" "sleep N" ... : touches in picture coordinates (1440x2560), turned when the phone lies upside down
R=$(sh /nura/htc10/sound/as-user "WAYLAND_DISPLAY=wayland-0 timeout 5 wlr-randr" 2>/dev/null | sed -n 's/.*Transform: //p'); [ "$R" = 180 ] && m=1 || m=0
for c in "$@"; do set -- $c; [ $1 = sleep ] && { sleep $2; continue; }; k=$1; a=$2 b=$3 d=$4 e=$5 ms=$6
[ $m = 1 ] && { a=$((1440-a)) b=$((2560-b)); [ -n "$d" ] && d=$((1440-d)) e=$((2560-e)); }; chroot /nura env NOWATCH=1 python3 /htc10/tap.py $k $a $b $d $e $ms >/dev/null; done; echo "turned: $R"
