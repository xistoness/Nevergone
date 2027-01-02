@echo off
rem Opens a building of the excursion, in a window, without the editor and
rem without a campaign. Double click and answer; Enter takes what is in [ ].
setlocal
if "%UE_ENGINE_DIR%"=="" set "UE_ENGINE_DIR=E:\Game Dev\UE_5.7"
set "EDITOR=%UE_ENGINE_DIR%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
  echo Unreal 5.7 not found: "%EDITOR%"
  echo Set UE_ENGINE_DIR to its folder.
  pause
  exit /b 1
)

:again
set "N=1"
set "SEED="
set "ZOMBIES="
set "BACK=1"
set "LYING=1"
set "VERSION="
set "RETURN="
set "MORE="

echo.
echo  1  Anel      Escola
echo  2  Corredor  Farmacia
echo  3  Salao     Delegacia
echo  4  Galpao    Mercado
echo  5  Galpao    Oficina
echo  6  Casas     Casas
set /p "N= Predio [1]: "
if "%N%"=="1" set "VERSION=Ring"
if "%N%"=="2" set "VERSION=Corridor"
if "%N%"=="3" set "VERSION=Hall"
if "%N%"=="4" set "VERSION=Shed"
if "%N%"=="5" set "VERSION=Workshop"
if "%N%"=="6" set "VERSION=Homes"
if not defined VERSION goto again

echo.
echo  A mesma semente levanta sempre o mesmo predio.
set /p "SEED= Semente [sorteada]: "
if not defined SEED set /a "SEED=%RANDOM% * 32768 + %RANDOM%"

echo.
set /p "ZOMBIES= Quantos zumbis [os do lugar]: "
if defined ZOMBIES set "MORE=-BuildingZombies=%ZOMBIES%"

echo.
echo  1  Sorteada, como no jogo
echo  2  Um zumbi vai para o caminho da volta
echo  3  O caminho da volta desaba
echo  4  Zumbis entram no predio
echo  5  Nada muda
set /p "BACK= Volta, depois de pegar o principal [1]: "
if "%BACK%"=="2" set "RETURN=Move"
if "%BACK%"=="3" set "RETURN=Collapse"
if "%BACK%"=="4" set "RETURN=Infest"
if "%BACK%"=="5" set "RETURN=Nothing"
if defined RETURN set "MORE=%MORE% -BuildingReturn=%RETURN%"

echo.
echo  1  Sorteado, como no jogo
echo  2  Com um zumbi deitado entre os corpos
echo  3  Sem nenhum
set /p "LYING= Zumbi deitado [1]: "
if "%LYING%"=="2" set "MORE=%MORE% -BuildingLying=true"
if "%LYING%"=="3" set "MORE=%MORE% -BuildingLying=false"

echo.
echo  A pistola vai sempre junto: Q saca e guarda. Cada tiro traz zumbis da rua.
echo  1  So vem quem os tiros chamarem
echo  2  A horda ja vem vindo desde o comeco
set "HORDE=1"
set /p "HORDE= Horda [1]: "
if "%HORDE%"=="2" set "MORE=%MORE% -BuildingHorde=true"

echo.
echo  Caixote com uma cinta pede Pericia 3; com duas, 4.
set "SKILL=4"
set /p "SKILL= Pericia de quem sai, de 1 a 5 [4]: "
set "MORE=%MORE% -BuildingSkill=%SKILL%"

echo.
echo  %VERSION%, semente %SEED% %MORE%
echo  A semente tambem fica no log, em Saved\Logs\Nevergone.log.
start "" "%EDITOR%" "%~dp0Nevergone.uproject" /Game/Cycle/BuildingKit/Maps/L_Building -game -windowed -ResX=1600 -ResY=900 -nosplash -culture=en -BuildingVersion=%VERSION% -BuildingSeed=%SEED% %MORE% %*
echo.
set /p "N= Enter para outro predio, ou feche esta janela: "
goto again
