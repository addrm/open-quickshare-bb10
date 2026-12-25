@echo off
REM Build dan package Open QuickShare (.bar) tanpa Momentics
call C:\bbndk\bbndk-env.bat
REM qcc breaks on spaces in the path: build from the 8.3 short path
cd /d "%~sdp0"
set INC=%QNX_TARGET%/usr/include
echo Folder include: %INC%
echo.
echo === 1/2 Compile (Device-Debug) ===
make -I "%INC%" Device-Debug
if errorlevel 1 goto gagal
echo.
echo === 2/2 Package .bar ===
call blackberry-nativepackager -package OpenQuickShare.bar bar-descriptor.xml -configuration Device-Debug -devMode
if errorlevel 1 goto gagal
echo.
echo SELESAI: %~dp0OpenQuickShare.bar
goto akhir
:gagal
echo.
echo GAGAL - salin semua teks error di atas dan kirim ke Claude.
:akhir
pause
