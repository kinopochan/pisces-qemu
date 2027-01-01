@echo off
rem kinocom93.bat [program.bin]  (or drop a .bin file on this icon)
rem   Default program: card\PISCES\BASIC.BIN
rem   SD card: card.img. If there is none, it is made from the "card" folder. Delete card.img to make it again.
setlocal
set "P=%~f1"
if "%~1"=="" set "P=%~dp0card\PISCES\BASIC.BIN"
cd /d "%~dp0"
if not exist "%P%" (
  echo Program not found: "%P%"
  pause
  exit /b 1
)
if not exist card.img (
  echo Making card.img from the card folder ...
  qemu-img.exe convert -O raw fat:card card.img || (
    if exist card.img del card.img
    pause
    exit /b 1
  )
)
qemu-system-pisces.exe -M kinocom93,audiodev=snd -audiodev sdl,id=snd -display sdl -serial stdio -drive if=sd,format=raw,file=card.img -kernel "%P%"
if errorlevel 1 pause
