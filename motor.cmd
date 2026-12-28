@echo off
rem LovellDPI engine (MinGW-w64 GCC). Writes build\LovellEngine.exe and runs the offline scope tests.
setlocal
cd /d "%~dp0"
set "source=src\engine"
set "out=build"
if not exist "%out%" mkdir "%out%" || exit /b 1
certutil.exe -hashfile "vendor\WinDivert.dll" SHA256 | findstr.exe /i "6110BFA44667405179C3E15E12AF1B62037E447ED59B054B19042032995E6C7E" >NUL || exit /b 1
certutil.exe -hashfile "vendor\WinDivert64.sys" SHA256 | findstr.exe /i "E69B5BA3F0CD6CFB2983E442636E7F0B342B61B15264B0328317D4559C82CF50" >NUL || exit /b 1
copy /b /y "vendor\WinDivert.dll" "%out%\WinDivert.dll" >NUL || exit /b 1
copy /b /y "vendor\WinDivert64.sys" "%out%\WinDivert64.sys" >NUL || exit /b 1
for %%L in (discord.txt roblox.txt discord-roblox.txt) do copy /b /y "lists\%%L" "%out%\%%L" >NUL || exit /b 1
set engine=%source%\goodbyedpi.c %source%\dnsredir.c %source%\blackwhitelist.c %source%\fakepackets.c %source%\service.c %source%\ttltrack.c %source%\utils\getline.c %source%\utils\repl_str.c
set gflags=-std=gnu11 "-I%source%" -O2 -fstack-protector-strong -D_FORTIFY_SOURCE=2 -fno-strict-aliasing -Wl,--no-insert-timestamp,--dynamicbase,--nxcompat,--high-entropy-va -s -static-libgcc
gcc.exe %gflags% -o "%out%\LovellEngine.exe" %engine% "%out%\WinDivert.dll" -lws2_32 -liphlpapi -l:libssp.a || exit /b 1
gcc.exe -DLOVELL_TEST_ONLY %gflags% -o "%out%\engine_check.exe" %engine% "%out%\WinDivert.dll" -lws2_32 -liphlpapi -l:libssp.a || exit /b 1
gcc.exe "-I%source%" -O2 -std=gnu11 -fno-strict-aliasing src\tests\scope_test.c "%source%\blackwhitelist.c" "%source%\dnsredir.c" "%source%\utils\getline.c" "%out%\WinDivert.dll" -lws2_32 -o "%out%\scope_test.exe" || exit /b 1
gcc.exe "-I%source%" -O2 -std=gnu11 -fno-strict-aliasing src\tests\fake_sni_test.c -o "%out%\fake_sni_test.exe" || exit /b 1
gcc.exe "-I%source%" -std=gnu11 -O2 src\tests\app_scope_test.c -lws2_32 -liphlpapi -o "%out%\app_scope_test.exe" || exit /b 1
pushd "%out%" || exit /b 1
.\scope_test.exe || exit /b 1
.\scope_test.exe --combined || exit /b 1
.\scope_test.exe --roblox || exit /b 1
.\fake_sni_test.exe || exit /b 1
.\app_scope_test.exe || exit /b 1
popd
exit /b 0
