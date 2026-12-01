@echo off
title CHELLES 3D - Installer VIPER (boules de feu avec les poings, vol, VIP 2468)
rem =====================================================================
rem  VIPER (01/12/2026) - UN SEUL FICHIER A LANCER
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez "TERMINE".
rem  Ce fichier :
rem    a) compile ChellesPouvoirs (BOULES DE FEU lancees avec les POINGS
rem       + poings qui brulent)
rem    b) lance Tools\Personnages\CREER_PERSONNAGES.bat : importe VIPER
rem       (corps, couleurs, animations du Bureau\VIPER 3D), l'ajoute dans
rem       Wraith.txt, puis recompile ChellesWraith et ChellesMenu (lobby)
rem  VIP : code commun 2468 dans le lobby.
rem  Sauvegardes des fichiers modifies : *.avant_viper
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
if not exist "C:\Users\CISCO\Desktop\VIPER 3D\Animations\lod_basic_shaded.fbx" (
    echo Le dossier du Bureau "VIPER 3D\Animations" est introuvable.
    pause
    exit /b 1
)
if not exist "%PROJET%\Tools\out" mkdir "%PROJET%\Tools\out"
set "PLUGINS=%PROJET%\Plugins"
set "ECHECS=0"

echo.
echo ===== ETAPE 1/2 : POINGS DE FEU (2 a 10 minutes) =====
for %%P in (ChellesPouvoirs) do (
    if exist "%PLUGINS%\%%P\%%P.uplugin" call :compiler %%P
)
if not "%ECHECS%"=="0" (
    echo.
    echo %ECHECS% plugin^(s^) en echec : envoyez une photo de cette fenetre a Claude.
    echo On continue quand meme avec l'import de VIPER.
)

echo.
echo ===== ETAPE 2/2 : import de VIPER + lobby (10 a 30 minutes) =====
echo (a la fin, appuyez sur une touche quand la fenetre le demande)
call "%PROJET%\Tools\Personnages\CREER_PERSONNAGES.bat"

echo.
if "%ECHECS%"=="0" (
    echo TERMINE. Ouvrez CHELLES 3D : lobby ^> PERSONNAGES ^> VIPER, code VIP 2468.
    echo   P = BOULES DE FEU des poings   ESPACE en l'air = voler    J = danser
) else (
    echo Termine avec %ECHECS% erreur^(s^) de compilation : envoyez une photo a Claude.
)
pause
exit /b %ECHECS%

:compiler
set "NOM=%~1"
set "SORTIE=%TEMP%\Chelles_Viper_%NOM%"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
echo.
echo ----- %NOM% : compilation (1 a 5 minutes)...
pushd "%UE%\Engine"
"%UE%\Engine\Binaries\DotNET\AutomationTool.exe" BuildPlugin -Plugin="%PLUGINS%\%NOM%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019 > "%PROJET%\Tools\out\viper_%NOM%.log" 2>&1
set "RESULTAT=%ERRORLEVEL%"
popd
if not "%RESULTAT%"=="0" (
    echo ECHEC de %NOM%. Journal : Tools\out\viper_%NOM%.log
    findstr /i /c:": error" "%PROJET%\Tools\out\viper_%NOM%.log"
    set /a ECHECS+=1
    goto :eof
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGINS%\%NOM%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGINS%\%NOM%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
echo %NOM% : OK
goto :eof
