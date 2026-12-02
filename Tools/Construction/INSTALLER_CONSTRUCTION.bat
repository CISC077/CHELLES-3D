@echo off
setlocal enabledelayedexpansion
title Installer le mode CONSTRUCTION - CHELLES 3D
rem ------------------------------------------------------------------
rem  02/12/2026. A lancer UNE fois, double-clic, Unreal FERME. 3 a 8 minutes.
rem  Ajoute le mode CONSTRUCTION : bouton CONSTRUCTION dans le menu du jeu,
rem  murs, sols, rampes, toits en bois / brique / metal, pioche, Alt + C.
rem  Ce fichier compile : ChellesConstruction (nouveau) et ChellesMenu (le bouton).
rem  Les fichiers sources sont deja en place. Copies d'avant : *.avant_construction
rem ------------------------------------------------------------------
cd /d "%~dp0"
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"

set "UE=C:\Program Files\Epic Games\UE_4.27"
for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\4.27" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do set "UE=%%b"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo  Unreal 4.27 introuvable dans "%UE%". Dis-le a Claude.
    pause
    exit /b 1
)

:attendre_unreal
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo.
    echo  Unreal est ouvert : ENREGISTRE ton travail, ferme Unreal, puis appuie sur une touche.
    pause >nul
    goto attendre_unreal
)

echo.
if not exist "%PROJET%\Plugins\ChellesConstruction\ChellesConstruction.uplugin" (
    echo  Le dossier Plugins\ChellesConstruction est introuvable. Dis-le a Claude.
    pause
    exit /b 1
)

echo  ===== compilation de 2 plugins, ne ferme pas cette fenetre =====
set "ECHECS=0"
call :compiler ChellesConstruction
call :compiler ChellesMenu
if not "%ECHECS%"=="0" (
    echo.
    echo  ECHEC de la compilation : le plugin en echec garde son ancienne version.
    echo  Dis-le a Claude, il lit Journal_compilation_complet.txt dans le dossier du plugin.
    pause
    exit /b 1
)

echo.
echo  TERMINE. Ouvre CHELLES 3D, fais Play :
echo   - menu du jeu (ou Echap en partie) : bouton CONSTRUCTION
echo   - 1 MUR, 2 SOL, 3 RAMPE, 4 TOIT, 5 PIOCHE (ou molette)
echo   - clic gauche construire, clic droit materiau, R tourner
echo   - Maj + clic droit modifier, Maj + clic gauche demonter
echo   - Alt + C ranger / ressortir les outils (pour te battre)
echo  Reglages : Plugins\ChellesConstruction\Construction.txt
pause
exit /b 0

:compiler
set "NOM=%~1"
set "PLUGIN=%PROJET%\Plugins\%NOM%"
set "SORTIE=%TEMP%\Chelles_Compile_%NOM%"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
echo.
echo  --- %NOM% ...
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019 > "%PLUGIN%\Journal_compilation_complet.txt" 2>&1
set "RESULTAT=%errorlevel%"
if not "%RESULTAT%"=="0" (
    echo  %NOM% : ECHEC
    findstr /i /c:": error" /c:": fatal error" "%PLUGIN%\Journal_compilation_complet.txt"
    set /a ECHECS+=1
    goto :eof
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
echo  %NOM% : OK
goto :eof
