#!/bin/bash
# Builds settings-list.so (helper for GNOME Settings on the phone): settings-list.c + shaders-ahead.c + about.c
cd ~/htc10-linux && cp src/nura/settings-list/*.c alpine/root/dev/about/ && timeout 100 ./alp.sh "cd /root/dev/about && gcc -O2 -Wall -Wno-unused-function -shared -fPIC -o settings-list.so settings-list.c shaders-ahead.c about.c" </dev/null
