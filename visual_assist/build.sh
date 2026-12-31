#!/bin/sh
# Needs static MinGW OpenCV 4.10.0 (BUILD_LIST=core,imgproc,video,calib3d,features2d,flann; BUILD_ZLIB=ON) in $CV.
cd "$(dirname "$0")"
CV=${CV:-/tmp/cvi}
x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -static -s -mwindows -municode main.cpp -o VisualAssist.exe -I$CV/include/opencv4 -I$CV/include \
  -L$CV/lib -L$CV/lib/opencv4/3rdparty -L$CV/x64/mingw/staticlib -lopencv_video4100 -lopencv_calib3d4100 -lopencv_features2d4100 \
  -lopencv_flann4100 -lopencv_imgproc4100 -lopencv_core4100 -lzlib -ld3d11 -ldwmapi -ldxgi -ldxguid -lgdi32 -luser32
