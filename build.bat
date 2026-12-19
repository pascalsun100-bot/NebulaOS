@echo off
setlocal
cd /d "%~dp0" || exit /b 1

echo [NebulaOS] Initializing Windows build environment...
where gcc >nul 2>nul
if errorlevel 1 (
    if exist "D:\CODE\Environment\c\msys2\ucrt64\bin\gcc.exe" (
        set "PATH=D:\CODE\Environment\c\msys2\ucrt64\bin;%PATH%"
    ) else if exist "C:\msys64\ucrt64\bin\gcc.exe" (
        set "PATH=C:\msys64\ucrt64\bin;%PATH%"
    )
)

where gcc >nul 2>nul || goto :no_gcc
where as >nul 2>nul || goto :no_tool
where ld >nul 2>nul || goto :no_tool
where objcopy >nul 2>nul || goto :no_tool
where python >nul 2>nul || goto :no_python

if not exist build mkdir build

set "CFLAGS=-m32 -march=i386 -Os -std=gnu11 -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -mno-sse -mno-mmx -msoft-float -mpreferred-stack-boundary=2 -fno-leading-underscore -Iinclude -Wall -Wextra -Werror"

echo [1/4] Assembling boot\boot.S ...
as --32 boot\boot.S -o build\boot.o || goto :fail
ld -m i386pe --image-base 0 -Ttext 0x7c00 build\boot.o -o build\boot.pe || goto :fail
objcopy -O binary -j .text build\boot.pe build\boot.bin || goto :fail

echo [2/4] Compiling kernel entry and C modules ...
gcc -m32 -c boot\entry.S -o build\entry.o || goto :fail
gcc %CFLAGS% -c kernel\kmain.c     -o build\kmain.o     || goto :fail
gcc %CFLAGS% -c kernel\idt.c       -o build\idt.o       || goto :fail
gcc %CFLAGS% -c kernel\rtc.c       -o build\rtc.o       || goto :fail
gcc %CFLAGS% -c drivers\vga.c      -o build\vga.o       || goto :fail
gcc %CFLAGS% -c drivers\keyboard.c -o build\keyboard.o  || goto :fail
gcc %CFLAGS% -c scheduler\sched.c  -o build\sched.o     || goto :fail
gcc %CFLAGS% -c memory\heap.c      -o build\heap.o      || goto :fail
gcc %CFLAGS% -c filesystem\ramfs.c -o build\ramfs.o     || goto :fail
gcc %CFLAGS% -c shell\shell.c      -o build\shell.o     || goto :fail
gcc %CFLAGS% -c apps\snake.c       -o build\snake.o     || goto :fail
gcc %CFLAGS% -c apps\guess.c       -o build\guess.o     || goto :fail
gcc %CFLAGS% -c apps\editor.c      -o build\editor.o    || goto :fail

echo [3/4] Linking kernel binary build\kernel.bin ...
ld -m i386pe --image-base 0 -T boot\link_win.ld build\entry.o build\kmain.o build\idt.o build\rtc.o build\vga.o build\keyboard.o build\sched.o build\heap.o build\ramfs.o build\shell.o build\snake.o build\guess.o build\editor.o -o build\kernel.pe || goto :fail
objcopy -O binary build\kernel.pe build\kernel.bin || goto :fail

echo [4/4] Building El Torito ISO NebulaOS.iso ...
python scripts\image.py || goto :fail

echo [OK] Build succeeded: NebulaOS.iso
exit /b 0

:no_gcc
echo [ERROR] gcc not found. Install MSYS2 UCRT64 or add it to PATH.
exit /b 1

:no_tool
echo [ERROR] GNU binutils (as/ld/objcopy) not found in PATH.
exit /b 1

:no_python
echo [ERROR] Python 3 not found in PATH.
exit /b 1

:fail
echo [ERROR] Build failed.
exit /b 1
