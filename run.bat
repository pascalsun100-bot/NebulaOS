@echo off
setlocal
cd /d "%~dp0" || exit /b 1

if not exist "NebulaOS.iso" (
    echo [NebulaOS] NebulaOS.iso not found, running build.bat first...
    call "%~dp0build.bat"
    if errorlevel 1 exit /b 1
)

set "QEMU="
where qemu-system-i386.exe >nul 2>nul && set "QEMU=qemu-system-i386.exe"
if not defined QEMU (
    where qemu-system-x86_64.exe >nul 2>nul && set "QEMU=qemu-system-x86_64.exe"
)
if not defined QEMU if exist "D:\CODE\Environment\c\msys2\ucrt64\bin\qemu-system-i386.exe" (
    set "PATH=D:\CODE\Environment\c\msys2\ucrt64\bin;%PATH%"
    set "QEMU=D:\CODE\Environment\c\msys2\ucrt64\bin\qemu-system-i386.exe"
)
if not defined QEMU if exist "C:\Program Files\qemu\qemu-system-i386.exe" (
    set "QEMU=C:\Program Files\qemu\qemu-system-i386.exe"
)

if not defined QEMU (
    echo [ERROR] QEMU not found. Please install QEMU or boot NebulaOS.iso in VMware.
    pause
    exit /b 1
)

echo [NebulaOS] Launching QEMU: %QEMU%
"%QEMU%" -m 64 -boot d -cdrom "%~dp0NebulaOS.iso" -nic none -rtc base=localtime
