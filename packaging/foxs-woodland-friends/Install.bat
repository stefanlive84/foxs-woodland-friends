@echo off
setlocal
cd /d "%~dp0"
title Fox's Woodland Friends - installer
set PKG=
for %%f in (foxs-woodland-friends-*.tar.xz) do set PKG=%%f
if "%PKG%"=="" (
  echo Cannot find the foxs-woodland-friends-*.tar.xz package next to this file.
  echo Extract the whole zip first, then run Install.bat from the extracted folder.
  pause
  exit /b 1
)
echo.
echo  Fox's Woodland Friends installer
echo  ================================
echo.
echo  Package: %PKG%
echo.
echo  FIRST INSTALL on a new player:
echo    1. Charge the player.
echo    2. Switch it OFF: hold the centre button until the screen goes dark.
echo    3. Hold DOWN on the D-pad while you plug the USB cable in.
echo       Let go when this window says it has found the player.
echo       (The player's screen stays dark. That is normal.)
echo    4. When asked, type  NO BACKSIES  and press Enter.
echo.
echo  UPDATING a player that already has the game:
echo    just plug it in switched on.
echo.
echo  Keep the cable in until it says "done: unplug the player".
echo.
pause
echo.
rockslop-cli.exe flash "%PKG%" --wait 600
echo.
if errorlevel 1 (
  echo  Something went wrong. The message above starts with an error number, E and 3 digits.
  echo  Look it up in ERRORS.txt in this folder, or see the README online.
) else (
  echo  Finished. Unplug the player and switch it on: hold the centre button.
)
echo.
pause
