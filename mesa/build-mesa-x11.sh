#!/bin/bash
# Mesa with X11 windows + desktop OpenGL for the HTC 10 (kgsl). Output: src/mesa-x11-out. Log: build-mesa-x11.log
cd ~/htc10-linux; rm -f build-mesa-x11.done
nice bash alp.sh "cd /src/mesa-kgsl && (rm -rf /src/build-mesa-x11; meson setup /src/build-mesa-x11 --prefix=/opt/gpu --libdir=lib --buildtype=release -Dplatforms=x11 -Dglx=dri -Degl=enabled -Dgbm=enabled -Dgles1=enabled -Dgles2=enabled -Dopengl=true -Dgallium-drivers=freedreno,softpipe -Dvulkan-drivers= -Dfreedreno-kmds=kgsl -Dllvm=disabled -Dglvnd=disabled -Dvideo-codecs= -Dgallium-va=disabled) && nice ninja -C /src/build-mesa-x11 -j4 && DESTDIR=/src/mesa-x11-out ninja -C /src/build-mesa-x11 install" > build-mesa-x11.log 2>&1
echo "exit $?" > build-mesa-x11.done
