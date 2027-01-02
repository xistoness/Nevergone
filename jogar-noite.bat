@echo off
rem Opens the night in a window, without the editor. Double click.
setlocal
if "%UE_ENGINE_DIR%"=="" set "UE_ENGINE_DIR=E:\Game Dev\UE_5.7"
set "EDITOR=%UE_ENGINE_DIR%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
  echo Unreal 5.7 not found: "%EDITOR%"
  echo Set UE_ENGINE_DIR to its folder.
  pause
  exit /b 1
)
set "NIGHT=1"
set /p "NIGHT=Which night, 1 to 8? [1] "
set "PREP="
if %NIGHT% GEQ 6 (
  echo From night 6 on: G starts with what a well played campaign has by then.
  set /p "PREP=Preparation, G for good or Enter for the usual one? "
)
echo.
echo  Everybody carries the pistol and one more:
echo  1  Shotguns for all
echo  2  Rifles for all
echo  3  Submachine guns for all
echo  4  One of each
set "GUNS=1"
set /p "GUNS=Weapons of the group? [1] "
set "WEAPONS="
if "%GUNS%"=="1" if /i not "%PREP%"=="G" set "WEAPONS=-NightWeapons=Shotgun"
if "%GUNS%"=="2" set "WEAPONS=-NightWeapons=Rifle"
if "%GUNS%"=="3" set "WEAPONS=-NightWeapons=SMG"
if "%GUNS%"=="4" set "WEAPONS=-NightWeapons=Shotgun,Rifle,SMG"
if /i "%PREP%"=="G" (set "PREP=-NightPrep=Good") else (set "PREP=")
start "" "%EDITOR%" "%~dp0Nevergone.uproject" /Game/Night/Maps/L_Night -game -windowed -ResX=1600 -ResY=900 -nosplash -culture=en -NightNumber=%NIGHT% %WEAPONS% %PREP% %*
