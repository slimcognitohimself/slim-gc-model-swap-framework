#!/bin/sh
# Model Swap Framework Installer (Windows launcher): freestanding, reproducible (no C runtime, /Brepro, no paths kept).
# Out: assets/Installer/Model Swap Framework Installer.exe
set -e
here="$(cd "$(dirname "$0")" && pwd)"
out="$here/../../assets/Installer/Model Swap Framework Installer.exe"
tmp="$(mktemp -d)"
cd "$here"
for lib in kernel32 user32 shell32 ole32; do
  case $lib in
    kernel32) f="GetModuleFileNameW GetFileAttributesW CreateFileW ReadFile WriteFile CloseHandle GetCommandLineW GetEnvironmentVariableW MultiByteToWideChar WideCharToMultiByte ExitProcess CreateProcessW";;
    user32) f="MessageBoxW";;
    shell32) f="SHBrowseForFolderW SHGetPathFromIDListW";;
    ole32) f="CoInitializeEx CoTaskMemFree";;
  esac
  { echo "LIBRARY $lib.dll"; echo "EXPORTS"; for x in $f; do echo "$x"; done; } > "$tmp/$lib.def"
  llvm-dlltool -m i386:x86-64 -d "$tmp/$lib.def" -l "$tmp/$lib.lib"
done
clang --target=x86_64-pc-windows-msvc -O2 -std=c11 -ffreestanding -fno-stack-protector -mno-stack-arg-probe \
  -fno-ident -ffile-prefix-map="$here"=. -Wall -Wextra -c installer_win.c -o "$tmp/installer.obj"
llvm-rc -no-preprocess -fo "$tmp/installer.res" installer.rc
lld-link /nologo /entry:start /subsystem:windows /nodefaultlib /Brepro /opt:ref /out:"$out" "$tmp/installer.obj" \
  "$tmp/installer.res" "$tmp/kernel32.lib" "$tmp/user32.lib" "$tmp/shell32.lib" "$tmp/ole32.lib" >/dev/null
rm -rf "$tmp"
echo "strings hits: $(strings -a "$out" | grep -ciE '/home/|/tmp/|/Users/' || true)"
ls -la "$out"
