@echo off
title CHELLES 3D - Installation des CHEVAUX
rem =====================================================================
rem  CHEVAUX EN LIBERTE (30/11/2026) - UN SEUL FICHIER A LANCER
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez "TERMINE".
rem  Ce fichier :
rem    a) cree le materiau des robes /Game/Chelles/Chevaux/M_Cheval_Robe
rem       et ajoute ce dossier aux dossiers cuits (Config\DefaultGame.ini,
rem       copie de sauvegarde DefaultGame.ini.avant_chevaux)
rem    b) compile le plugin Plugins\ChellesChevaux
rem  La carte Rachid n'est PAS modifiee.
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
if not exist "%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" (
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
if not exist "%PROJET%\Content\HorseStarterKit\Blueprint\BP_Rideable_LightBrown_Horse.uasset" (
    echo Le pack HorseStarterKit est introuvable dans Content\HorseStarterKit.
    pause
    exit /b 1
)
if not exist "%PROJET%\Tools\out" mkdir "%PROJET%\Tools\out"
copy /y "%~dp0creer_robes_chevaux.py" "%TEMP%\chelles_chevaux.py" >nul

echo.
echo ===== 1/2 Materiau des robes des chevaux (1 a 5 minutes) =====
"%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" "%PROJET%\FPS_Chelles.uproject" -run=pythonscript -script="%TEMP%\chelles_chevaux.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nosplash -stdout > "%PROJET%\Tools\out\chevaux.log" 2>&1
if exist "%PROJET%\Tools\out\chevaux_python.txt" type "%PROJET%\Tools\out\chevaux_python.txt"
if not exist "%PROJET%\Content\Chelles\Chevaux\M_Cheval_Robe.uasset" (
    echo.
    echo ATTENTION : le materiau n'a pas ete cree. Les chevaux auront les couleurs du pack.
    echo Envoyez a Claude le fichier : %PROJET%\Tools\out\chevaux.log
)

echo.
echo ===== 2/2 Compilation du plugin ChellesChevaux =====
call "%PROJET%\Plugins\ChellesChevaux\Compiler_le_plugin.bat"
