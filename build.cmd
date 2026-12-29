@echo off
rem Builds out\Spyglass.zip. Needs Visual Studio with C++
setlocal
if not defined VSCMD_VER for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if exist out rmdir /s /q out
mkdir out\obj out\Spyglass\data
set VSLANG=1033
set FLAGS=/nologo /std:c++17 /O2 /MP /W3 /GS- /MT /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /Foout\obj\
cl %FLAGS% /EHsc- /LD server\*.cpp /Feout\Spyglass\server.dll user32.lib ws2_32.lib /link /IMPLIB:out\obj\server.lib || exit /b 1
rc /nologo /foout\obj\spyglass.res setup\spyglass.rc || exit /b 1
cl %FLAGS% /EHsc setup\*.cpp out\obj\spyglass.res /Feout\Spyglass\Spyglass.exe bcrypt.lib ole32.lib user32.lib advapi32.lib gdi32.lib d2d1.lib dwrite.lib winhttp.lib /link /SUBSYSTEM:WINDOWS || exit /b 1
copy README.md out\Spyglass\README.txt >nul
copy LICENSE out\Spyglass\LICENSE.txt >nul
xcopy /e /q /y data out\Spyglass\data >nul
rmdir /s /q out\obj
rem no local time in the archive
set TZ=UTC0
%SystemRoot%\System32\tar.exe -a -c -f out\Spyglass.zip -C out Spyglass
