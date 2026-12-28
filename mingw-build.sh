#!/usr/bin/env bash
# Cross-build LovellDPI with MinGW-w64 on Linux (CI and quick compile checks).
# Windows releases still use motor.cmd + build.cmd + Paketle.ps1.
set -euo pipefail
cd "$(dirname "$0")"
CC=${CC:-x86_64-w64-mingw32-gcc}
CXX=${CXX:-x86_64-w64-mingw32-g++}
RC=${RC:-x86_64-w64-mingw32-windres}
out=build
src=src/engine
mkdir -p "$out"
cp vendor/WinDivert.dll vendor/WinDivert64.sys "$out"/
cp lists/discord.txt lists/roblox.txt lists/discord-roblox.txt "$out"/

engine="$src/goodbyedpi.c $src/dnsredir.c $src/blackwhitelist.c $src/fakepackets.c $src/service.c $src/ttltrack.c $src/utils/getline.c $src/utils/repl_str.c"
gflags="-std=gnu11 -I$src -O2 -Wall -Wno-unused-function -fno-strict-aliasing -s -static-libgcc"
$CC $gflags -o "$out/LovellEngine.exe" $engine "$out/WinDivert.dll" -lws2_32 -liphlpapi
$CC -DLOVELL_TEST_ONLY $gflags -o "$out/engine_check.exe" $engine "$out/WinDivert.dll" -lws2_32 -liphlpapi
$CC -I$src -O2 -std=gnu11 -fno-strict-aliasing src/tests/scope_test.c $src/blackwhitelist.c $src/dnsredir.c $src/utils/getline.c "$out/WinDivert.dll" -lws2_32 -o "$out/scope_test.exe"
$CC -I$src -O2 -std=gnu11 src/tests/fake_sni_test.c -o "$out/fake_sni_test.exe"
$CC -I$src -O2 -std=gnu11 src/tests/app_scope_test.c -lws2_32 -liphlpapi -o "$out/app_scope_test.exe"

# Portable test that runs on the build host itself.
gcc -DLOVELL_PORTABLE -I$src -O2 -std=gnu11 src/tests/fake_sni_test.c -o "$out/fake_sni_test"
"./$out/fake_sni_test"

libs="-static -lgdiplus -lgdi32 -luser32 -lcomctl32 -lshell32 -lole32 -ldwmapi -luuid -ltaskschd -lcomdlg32 -loleaut32 -lnormaliz -ladvapi32 -lbcrypt -lpsapi -lwinhttp -liphlpapi -lws2_32 -lshlwapi -ldnsapi"
cxxflags="-std=c++17 -O2 -DWIN32_LEAN_AND_MEAN -Wall -Wno-unknown-pragmas -Wno-misleading-indentation -Isrc/panel"
(cd src/panel && $RC -c 65001 panel.rc -O coff -o ../../$out/panel.res.o)
$CXX $cxxflags -municode -mwindows -s src/panel/panel.cpp "$out/panel.res.o" -o "$out/LovellDPI.exe" $libs
$CXX $cxxflags -municode -mwindows -DPREVIEW src/panel/panel.cpp "$out/panel.res.o" -o "$out/preview.exe" $libs
$CXX $cxxflags src/tests/ctl.cpp -o "$out/ctl.exe" $libs
$CXX $cxxflags src/tests/check.cpp -o "$out/check.exe" $libs
echo "MinGW build finished: $out/LovellDPI.exe, $out/LovellEngine.exe"

