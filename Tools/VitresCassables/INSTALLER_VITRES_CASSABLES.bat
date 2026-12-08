@echo off
chcp 65001 >nul
title CHELLES 3D - Vitres cassables
rem =====================================================================
rem  VITRES CASSABLES : tirer sur une vitre (fenetre, vitrine, voiture...)
rem  la fissure puis la brise (eclats de verre + bruit de verre casse).
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez "TERMINE".
rem  - compile le plugin ChellesVitres
rem  - cree les sons, la fissure et le materiau "vitre partie" dans Content\Chelles\Vitres
rem  Reglages ensuite : Plugins\ChellesVitres\Vitres.txt (Bloc-notes)
rem  Copies avant : Tools\VitresCassables\Sauvegardes\
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
set "PLUGIN=%PROJET%\Plugins\ChellesVitres"
set "ICI=%PROJET%\Tools\VitresCassables"

if not exist "%PLUGIN%\ChellesVitres.uplugin" (
    echo Le dossier Plugins\ChellesVitres est introuvable.
    pause
    exit /b 1
)
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)

for /f %%D in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HH\hmm"') do set "DATE=%%D"
if not exist "%ICI%\Sauvegardes\%DATE%" mkdir "%ICI%\Sauvegardes\%DATE%"
copy /y "%PROJET%\Config\DefaultGame.ini" "%ICI%\Sauvegardes\%DATE%\" >nul
echo Copie de DefaultGame.ini : %ICI%\Sauvegardes\%DATE%

echo.
echo ===== ETAPE 1/2 : compilation du plugin ChellesVitres (1 a 5 minutes) =====
set "SORTIE=%TEMP%\CVitres"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
pushd "%UE%\Engine"
"%UE%\Engine\Binaries\DotNET\AutomationTool.exe" BuildPlugin -Plugin="%PLUGIN%\ChellesVitres.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019 > "%ICI%\compilation.log" 2>&1
set "RESULTAT=%ERRORLEVEL%"
popd
if not "%RESULTAT%"=="0" (
    findstr /i /c:": error" /c:"ERROR:" "%ICI%\compilation.log"
    echo.
    echo ECHEC de la compilation. Dites-le a Claude : il lira Tools\VitresCassables\compilation.log
    echo Rien n'a ete modifie dans le jeu.
    pause
    exit /b 1
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
if errorlevel 1 (
    echo ECHEC de la copie du plugin : un Unreal est encore ouvert ?
    pause
    exit /b 1
)
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
rem Le plugin attendait, desactive, que cet installateur soit lance : maintenant qu'il est compile, on l'active
if exist "%ICI%\ChellesVitres.uplugin" copy /y "%ICI%\ChellesVitres.uplugin" "%PLUGIN%\ChellesVitres.uplugin" >nul
echo Plugin compile et active.

echo.
echo ===== ETAPE 2/2 : sons, fissure et materiaux dans le projet (2 a 5 minutes, sans fenetre) =====
copy /y "%ICI%\creer_vitres.py" "%TEMP%\chelles_vitres.py" >nul
"%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" "%PROJET%\FPS_Chelles.uproject" -run=pythonscript -script="%TEMP%\chelles_vitres.py" -unattended -nosplash -nop4 > "%ICI%\unreal.log" 2>&1

echo.
echo ===== Resultat =====
type "%ICI%\vitres.log"
echo.
echo En jeu : tirez sur une fenetre, une vitrine ou une voiture.
echo Test (console touche ²) : Chelles.Vitres Quoi  puis  Chelles.Vitres Tester
echo Reglages : %PLUGIN%\Vitres.txt
echo Pour le MULTIJOUEUR sur le VPS : Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat puis 4_METTRE_A_JOUR_LE_VPS.bat
pause
