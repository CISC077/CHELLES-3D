@echo off
rem ------------------------------------------------------------------
rem  BUS NAVETTE - CHELLES 3D (double-clic, Unreal FERME)
rem  Remplace l'ancien tramway : 2 bus sur les routes, un dans chaque sens,
rem  qui s'arretent aux VRAIS arrets de bus de Chelles (OpenStreetMap), dans la zone de la carte.
rem   1. telecharge les arrets de bus de Chelles (Internet, quelques secondes)
rem   2. compile le plugin Plugins\ChellesBus (1 a 5 minutes)
rem   3. ouvre Unreal, pose les arrets dans Rachid, enregistre et referme (quelques minutes)
rem  Journal : Tools\Navette\navette.log
rem ------------------------------------------------------------------
setlocal
title Installation du bus navette
set "UE=C:\Program Files\Epic Games\UE_4.27"
set "ICI=%~dp0"
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "PLUGIN=%PROJET%\Plugins\ChellesBus"

if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Unreal 4.27 introuvable dans "%UE%".
    pause
    exit /b 1
)
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)
tasklist /fi "imagename eq VehicleGame.exe" | find /i "VehicleGame.exe" >nul
if not errorlevel 1 (
    echo Le jeu est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)

echo.
echo ===== 1/3 Telechargement des vrais arrets de bus de Chelles...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ICI%telecharger_arrets.ps1"
if errorlevel 1 (
    echo.
    echo ECHEC : impossible de telecharger les arrets de bus. Verifiez Internet et relancez.
    pause
    exit /b 1
)

echo.
echo ===== 2/3 Compilation du plugin ChellesBus (1 a 5 minutes)...
set "SORTIE=%TEMP%\ChellesBus_Compile"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\ChellesBus.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019
set "RESULTAT=%errorlevel%"
for /f "delims=" %%F in ('dir /b /s /o-d "%APPDATA%\Unreal Engine\AutomationTool\Logs\UBT-UE4*-Win64-*.txt" 2^>nul') do (
    copy /y "%%F" "%PLUGIN%\Journal_compilation.txt" >nul
    goto journal_copie
)
:journal_copie
if not "%RESULTAT%"=="0" (
    echo.
    echo ===== ERREURS - journal complet : Plugins\ChellesBus\Journal_compilation.txt =====
    if exist "%PLUGIN%\Journal_compilation.txt" findstr /i /c:": error" /c:": fatal error" "%PLUGIN%\Journal_compilation.txt"
    echo.
    echo ECHEC de la compilation. Rien n'a ete change dans la carte. Dites-le a Claude.
    pause
    exit /b 1
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
echo Plugin ChellesBus compile.

echo.
echo ===== 3/3 Unreal s'ouvre, pose les arrets dans Rachid, enregistre et se referme (quelques minutes)...
set "RELAIS=%TEMP%\chelles_navette_relais.py"
> "%RELAIS%" echo exec(open(r"%ICI%poser_arrets_navette.py", encoding="utf-8").read())
set "CHELLES_QUITTER=1"
set "CHELLES_NAVETTE_RETIRER="
"%UE%\Engine\Binaries\Win64\UE4Editor.exe" "%PROJET%\FPS_Chelles.uproject" /Game/Maps/Rachid -ExecutePythonScript="%RELAIS%"

echo.
echo ===== Resultat =====
type "%ICI%navette.log"
echo.
echo Lancez le jeu : 2 navettes roulent dans le quartier, une dans chaque sens.
pause
