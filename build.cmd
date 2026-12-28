@echo off
rem LovellDPI panel (MSVC). Outputs go to build\. Run motor.cmd first.
setlocal
set "vsroot="
for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%V"
if not defined vsroot exit /b 1
call "%vsroot%\VC\Auxiliary\Build\vcvars64.bat" >NUL || exit /b 1
set "root=%~dp0"
set "out=%root%build"
if not exist "%out%" mkdir "%out%" || exit /b 1
set cflags=/nologo /std:c++17 /EHsc /utf-8 /O2 /MT /W4 /permissive- /guard:cf /DWIN32_LEAN_AND_MEAN /I"%root%src\panel" /Fo"%out%\\" /Fd"%out%\\"
if "%1"=="test" (
 cl %cflags% "%root%src\tests\check.cpp" /Fe:"%out%\check.exe" || exit /b 1
 "%out%\check.exe" || exit /b 1
 exit /b 0
)
if "%1"=="ctl" (
 cl %cflags% "%root%src\tests\ctl.cpp" /Fe:"%out%\ctl.exe" || exit /b 1
 "%out%\ctl.exe"
 if errorlevel 1 exit /b 1
 exit /b 0
)
if not exist "%out%\LovellEngine.exe" (echo build\LovellEngine.exe yok. Once motor.cmd calistir. & exit /b 1)
pushd "%root%src\panel" || exit /b 1
rc /nologo /c65001 /fo "%out%\panel.res" panel.rc
set "rcerr=%errorlevel%"
popd
if not "%rcerr%"=="0" exit /b 1
if "%1"=="preview" (
 cl %cflags% /DPREVIEW /Zi "%root%src\panel\panel.cpp" "%out%\panel.res" /Fe:"%out%\preview.exe" /link /DEBUG /OPT:REF /OPT:ICF /INCREMENTAL:NO /MANIFEST:NO /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /guard:cf || exit /b 1
 exit /b 0
)
cl %cflags% "%root%src\panel\panel.cpp" "%out%\panel.res" /Fe:"%out%\LovellDPI.exe" /link /MANIFEST:NO /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /guard:cf
exit /b %errorlevel%
