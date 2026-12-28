cd /home/claude/smu; mkdir -p /tmp/o /tmp/gen; sed "s/@PROJECT_VERSION@/3.4.0/g; s/@PROJECT_VERSION_MAJOR@/3/g; s/@PROJECT_VERSION_MINOR@/4/g; s/@PROJECT_VERSION_PATCH@/0/g; s/@[A-Za-z_]*@/0/g" cmake/smu_version.h.in > /tmp/gen/smu_version.h
T=third_party
INC="-I/tmp/sh -I/tmp/gen -DDWMWA_CAPTION_COLOR=35 -DDWMWA_TEXT_COLOR=36 -DDWMWA_BORDER_COLOR=34 -Iapp -Icore -Iplatform -Iplatform/windows -I$T/imgui -I$T/ImGuiFileDialog -I$T/miniz -I$T/windivert -I$T/json -Iresources/windows -I$T/SDL3-windows/include -I$T/lua/include"
SRC=$(sed -n '/set(SMU_WINDOWS_SOURCES/,/^    )/p' CMakeLists.txt | tr -d '\r' | grep -E '\.(cpp|c)"' | sed "s#[ \"]##g; s#\${SMU_IMGUI_DIR}#$T/imgui#; s#\${SMU_APP_DIR}#app#; s#\${SMU_CORE_DIR}#core#; s#\${SMU_PLATFORM_DIR}#platform#; s#\${SMU_UPDATER_DIR}#platform/updater#; s#\${SMU_PLATFORM_WINDOWS_DIR}#platform/windows#; s#\${SMU_IMGUIFILEDIALOG_DIR}#$T/ImGuiFileDialog#; s#\${SMU_MINIZ_DIR}#$T/miniz#")
for f in $SRC $T/lua/src/l*.c; do case $f in */lua.c|*/luac.c) continue;; esac
 o=/tmp/o/$(echo $f|tr / _).o; [ $o -nt $f ] && continue
 if [[ $f == *.c ]]; then C=x86_64-w64-mingw32-gcc-posix; S=; else C=x86_64-w64-mingw32-g++-posix; S="-std=c++20 -include algorithm -include memory"; fi
 echo "$C $S -O2 -w -DUNICODE -D_UNICODE -DNDEBUG -DSMU_USE_PLATFORM_ENTRYPOINT=1 $INC -c $f -o $o || echo FAIL $f"
done > /tmp/cmds
timeout 270 xargs -d '\n' -P4 -I{} sh -c '{}' < /tmp/cmds 2>&1 | grep -E 'error|FAIL' | head -30
