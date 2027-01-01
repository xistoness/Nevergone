@echo off
rem The CM4/M6 zombie and Quinn, side by side, playing the same animations.
rem Left/Right: animation. Space: pause. A/D: turn. W/S: distance. R: go round.
setlocal
if "%UE_ENGINE_DIR%"=="" set "UE_ENGINE_DIR=E:\Game Dev\UE_5.7"
set "EDITOR=%UE_ENGINE_DIR%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
  echo Unreal 5.7 not found: "%EDITOR%"
  echo Set UE_ENGINE_DIR to its folder.
  pause
  exit /b 1
)
start "" "%EDITOR%" "%~dp0Nevergone.uproject" /Game/Cycle/AnimationTest/L_Animations -game -windowed -ResX=1600 -ResY=900 -nosplash -culture=en %*
