# compares the original driver file with ours: every name the other Mesa libraries take from it must be there
cd /src/mesa-nura-check; N=${1:-/src/build-mesa-nura/src/gallium/targets/dri/libgallium-26.3.2.so}
nm -D --defined-only orig/libgallium-26.3.2.so | awk '{print $NF}' | sed 's/@.*//' | sort -u > o.txt; nm -D --defined-only $N | awk '{print $NF}' | sed 's/@.*//' | sort -u > n.txt
for l in libEGL.so.1 libgbm.so.1 libGLESv2.so.2 libGL.so.1 dri_gbm.so libdril_dri.so; do nm -D --undefined-only orig/$l | awk '{print $NF}' | sed 's/@.*//' | sort -u > u.txt; comm -12 u.txt o.txt > need.txt; echo "$l takes $(wc -l < need.txt) names, missing in ours: $(comm -23 need.txt n.txt | tr '\n' ' ')"; done
echo "original has $(wc -l < o.txt) names, ours $(wc -l < n.txt)"; readelf -d orig/libgallium-26.3.2.so | grep -E "NEEDED|SONAME" | awk '{print $NF}' | tr '\n' ' '; echo; readelf -d $N | grep -E "NEEDED|SONAME" | awk '{print $NF}' | tr '\n' ' '; echo
