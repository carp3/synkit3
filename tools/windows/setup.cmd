@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Once: double-click. A SYNC 3 firmware package is optional: drag it onto this file, or give its path when asked.
cd /d "%~dp0"
echo synkit3: apps for Ford SYNC 3
echo.
set "PACKAGE=%~1"
if not defined PACKAGE (
  echo If you have a SYNC 3 firmware package, the same one that synemu3 uses, apps can also read the car's signals by name:
  echo   NU5T-14G381-AE  SYNC 3.4.26057  https://cyanlabs.net/fhub/sync3/sw-db/?ivsu=NU5T-14G381-AE
  echo   NU5T-14G381-AD  SYNC 3.4.23188  https://cyanlabs.net/fhub/sync3/sw-db/?ivsu=NU5T-14G381-AD
  echo.
  set /p "PACKAGE=Drag the package, or its zip or folder, into this window. Without one, just press Enter: "
)
if not defined PACKAGE goto without
set "PACKAGE=%PACKAGE:"=%"
call synkit.cmd setup "%PACKAGE%"
goto done
:without
call synkit.cmd setup
:done
if errorlevel 1 (
  echo.
  echo Setup did not finish, see the message above. Run setup.cmd again.
  pause
  exit /b 1
)
echo.
set "PATH=%PATH%;%~dp0bin"
echo You can type synkit commands here, for example:  synkit build examples\hello
cmd /k
