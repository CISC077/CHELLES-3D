@echo off
rem ------------------------------------------------------------------
rem  RETIRER LES ARRETS DE LA NAVETTE - CHELLES 3D (double-clic, Unreal FERME)
rem  Enleve de Rachid les arrets poses par INSTALLER_NAVETTE.bat et reactive les anciens arrets.
rem  Pour couper aussi les navettes : Navette=Non dans Plugins\ChellesBus\Bus.txt
rem  Journal : Tools\Navette\navette.log
rem ------------------------------------------------------------------
setlocal
set "UE=C:\Program Files\Epic Games\UE_4.27"
set "ICI=%~dp0"
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)
set "RELAIS=%TEMP%\chelles_navette_relais.py"
> "%RELAIS%" echo exec(open(r"%ICI%poser_arrets_navette.py", encoding="utf-8").read())
set "CHELLES_QUITTER=1"
set "CHELLES_NAVETTE_RETIRER=1"
echo Unreal s'ouvre, travaille puis se referme tout seul (quelques minutes)...
"%UE%\Engine\Binaries\Win64\UE4Editor.exe" "%PROJET%\FPS_Chelles.uproject" /Game/Maps/Rachid -ExecutePythonScript="%RELAIS%"
echo.
type "%ICI%navette.log"
pause
