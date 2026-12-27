#!/bin/bash
# Tests the autofocus logic (af.cpp) on the Pi with curves recorded on the phone.
~/htc10-linux/alp.sh 'cd /src/libcamera && L=libcamera && B=build && g++ -std=c++20 -O1 -w -DLIBCAMERA_BASE_PRIVATE -include $B/config.h -I$L -I$L/include -I$L/src/ipa -I$L/src -I$L/src/ipa/softisp -I$B/include -I$B/include/libcamera/ipa -I$B/src/ipa -I$B test/af-sim.cpp $L/src/ipa/softisp/algorithms/af.cpp $(find $B/src/ipa/libipa -name "*.a") -Lout/usr/local/lib -lcamera -lcamera-base -o /tmp/af-sim 2>&1 | grep -E "error|undefined" | head -20; LD_LIBRARY_PATH=out/usr/local/lib /tmp/af-sim'
