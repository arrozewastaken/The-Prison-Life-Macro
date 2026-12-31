#!/bin/bash
# Cross-builds the Windows exe with MinGW-w64 (posix threads).
# Usage: SDL3_LIB=/path/to/mingw/libSDL3.a ./build-mingw.sh
# Build SDL3_LIB from third_party/SDL with -DSDL_STATIC=ON -DSDL_SHARED=OFF.
set -eo pipefail
cd "$(dirname "$0")"
B=${BUILD_DIR:-/tmp/tpm-build}; SDL3_LIB=${SDL3_LIB:-/tmp/sdl/libSDL3.a}; T=third_party
P=x86_64-w64-mingw32
mkdir -p $B/o $B/gen $B/sh
sed "s/@PROJECT_VERSION@/3.4.0/g; s/@PROJECT_VERSION_MAJOR@/3/g; s/@PROJECT_VERSION_MINOR@/4/g; s/@PROJECT_VERSION_PATCH@/0/g; s/@[A-Za-z_]*@/0/g" cmake/smu_version.h.in > $B/gen/smu_version.h
echo '#include <softpub.h>' > $B/sh/Softpub.h
INC="-I$B/sh -I$B/gen -DDWMWA_CAPTION_COLOR=35 -DDWMWA_TEXT_COLOR=36 -DDWMWA_BORDER_COLOR=34 -Iapp -Icore -Iplatform -Iplatform/windows -I$T/imgui -I$T/ImGuiFileDialog -I$T/miniz -I$T/windivert -I$T/json -Iresources/windows -I$T/SDL3-windows/include -I$T/lua/include"
SRC=$(sed -n '/set(SMU_WINDOWS_SOURCES/,/^    )/p' CMakeLists.txt | tr -d '\r' | grep -E '\.(cpp|c)"' | sed "s#[ \"]##g; s#\${SMU_IMGUI_DIR}#$T/imgui#; s#\${SMU_APP_DIR}#app#; s#\${SMU_CORE_DIR}#core#; s#\${SMU_PLATFORM_DIR}#platform#; s#\${SMU_UPDATER_DIR}#platform/updater#; s#\${SMU_PLATFORM_WINDOWS_DIR}#platform/windows#; s#\${SMU_IMGUIFILEDIALOG_DIR}#$T/ImGuiFileDialog#; s#\${SMU_MINIZ_DIR}#$T/miniz#")
: > $B/cmds
for f in $SRC $T/lua/src/l*.c mingw-shim.c; do
  case $f in */lua.c|*/luac.c) continue;; esac
  o=$B/o/$(echo $f | tr / _).o
  if [[ $f == *.c ]]; then C=$P-gcc-posix; S=; else C=$P-g++-posix; S="-std=c++20 -include algorithm -include memory"; fi
  # app_ui.cpp includes the TPM .inl files, so it is always rebuilt.
  [ $o -nt $f ] && [[ $f != app/app_ui.cpp ]] && continue
  echo "$C $S -O2 -w -DUNICODE -D_UNICODE -DNDEBUG -DSMU_USE_PLATFORM_ENTRYPOINT=1 $INC -c $f -o $o" >> $B/cmds
done
xargs -d '\n' -P$(nproc) -I{} sh -c '{}' < $B/cmds
(cd resources/windows && sed "s#\\\\\\\\#/#g" spencer_macro_utilities.rc > $B/gen/app.rc && $P-windres -I$B/gen -I. $B/gen/app.rc -O coff -o $B/res.o
 echo '1 24 "pl.manifest"' | $P-windres -I. -O coff -o $B/manifest.o)
$P-g++-posix -static -s -mwindows -municode $B/o/*.o $B/res.o $B/manifest.o $SDL3_LIB -o "$B/The Prison Life Macro v1.3.exe" -lopengl32 -luser32 -lcomdlg32 -lgdi32 -lshell32 -lole32 -loleaut32 -luuid -ladvapi32 -lwinmm -lversion -lsetupapi -lcfgmgr32 -liphlpapi -limm32 -lshlwapi -lwininet -lwintrust -lcrypt32 -lshcore -ldwmapi -lxinput -lws2_32
echo "Built $B/The Prison Life Macro v1.3.exe"
