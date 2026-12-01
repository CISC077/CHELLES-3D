@echo off
setlocal enabledelayedexpansion
title Feux rouges a tous les croisements - CHELLES 3D
rem ------------------------------------------------------------------
rem  A lancer UNE fois, double-clic, Unreal FERME.
rem  01/12/2026 : FEUX TRICOLORES A TOUS LES CROISEMENTS de la map Rachid.
rem  Les voitures ET les 2 bus navettes s'arretent au rouge.
rem  Recompile Plugins\ChellesCirculation et Plugins\ChellesBus.
rem  Copies d'avant : fichiers *.avant_feux_partout dans ces deux plugins.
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
echo  ===== compilation de 2 plugins, 2 a 6 minutes, ne ferme pas cette fenetre =====
set "ECHECS=0"
call :compiler ChellesCirculation
call :compiler ChellesBus
if not "%ECHECS%"=="0" (
    echo.
    echo  ECHEC de la compilation : le plugin en echec garde son ancienne version.
    echo  Dis-le a Claude, il lit Journal_compilation_complet.txt dans le dossier du plugin.
    pause
    exit /b 1
)

echo.
echo  TERMINE. Rouvre CHELLES 3D, lance la map Rachid :
echo   - des feux a TOUS les croisements (pas aux ronds-points),
echo   - les voitures et les bus navettes s'arretent au rouge.
echo  Le journal du jeu dit combien : ligne "Feux tricolores : N carrefour(s)".
echo.
echo  Pour le serveur VPS, ensuite comme d'habitude : 2_CREER_LE_SERVEUR puis 4_METTRE_A_JOUR_LE_VPS.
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
