@echo off
title CHELLES 3D - Installer NOAH et L'INCONNU (looks Alt+K)
rem =====================================================================
rem  NOAH et L'INCONNU (01/12/2026) - UN SEUL FICHIER A LANCER
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez "TERMINE".
rem  Ce fichier compile :
rem    a) ChellesWraith : les 2 persos du pack Action_Male_and_Female,
rem       6 looks chacun, Alt+K = look suivant (aussi en multijoueur)
rem    b) ChellesMenu : leurs cartes dans le lobby, avec leur 1er look
rem  Les looks se reglent sans recompiler : Plugins\ChellesWraith\Wraith.txt (lignes Look=)
rem  Les pouvoirs : Plugins\ChellesPouvoirs\Personnages.txt
rem  Sauvegardes des fichiers modifies : *.avant_noah
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
if not exist "%UE%\Engine\Binaries\DotNET\AutomationTool.exe" (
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
if not exist "%PROJET%\Content\Action_Male_and_Female\Meshes\UE4_Male\SK_Regular_Male_Form_Standalone.uasset" (
    echo Le pack Action_Male_and_Female est introuvable dans Content.
    pause
    exit /b 1
)
if not exist "%PROJET%\Tools\out" mkdir "%PROJET%\Tools\out"
set "PLUGINS=%PROJET%\Plugins"
set "ECHECS=0"

echo.
echo ===== NOAH et L'INCONNU : compilation (2 a 10 minutes) =====
for %%P in (ChellesWraith ChellesMenu) do (
    if exist "%PLUGINS%\%%P\%%P.uplugin" call :compiler %%P
)

echo.
if "%ECHECS%"=="0" (
    echo TERMINE. Ouvrez CHELLES 3D : lobby ^> PERSONNAGES ^> NOAH ou L'INCONNU.
    echo   Alt+K = look suivant   P = pouvoir   ESPACE en l'air = voler
) else (
    echo Termine avec %ECHECS% erreur^(s^) de compilation : envoyez une photo de cette fenetre a Claude.
)
pause
exit /b %ECHECS%

:compiler
set "NOM=%~1"
set "SORTIE=%TEMP%\Chelles_Noah_%NOM%"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
echo.
echo ----- %NOM% : compilation (1 a 5 minutes)...
pushd "%UE%\Engine"
"%UE%\Engine\Binaries\DotNET\AutomationTool.exe" BuildPlugin -Plugin="%PLUGINS%\%NOM%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019 > "%PROJET%\Tools\out\noah_%NOM%.log" 2>&1
set "RESULTAT=%ERRORLEVEL%"
popd
if not "%RESULTAT%"=="0" (
    echo ECHEC de %NOM%. Journal : Tools\out\noah_%NOM%.log
    findstr /i /c:": error" "%PROJET%\Tools\out\noah_%NOM%.log"
    set /a ECHECS+=1
    goto :eof
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGINS%\%NOM%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGINS%\%NOM%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
echo %NOM% : OK
goto :eof
