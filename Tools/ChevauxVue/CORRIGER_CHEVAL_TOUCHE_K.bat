@echo off
title CHELLES 3D - Chevaux : perso choisi visible sur le cheval (correctif touche K)
rem =====================================================================
rem  CORRECTIF CHEVAUX (15/12/2026)
rem  Le perso choisi apparait bien sur le cheval et ne disparait plus apres K.
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez la fin.
rem  Ce fichier recompile seulement le plugin Plugins\ChellesChevaux.
rem  Ancien fichier garde : Plugins\ChellesChevaux\Source\ChellesChevaux\Private\CavalierVisible.h.avant_correctif_K
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "PLUGIN=%PROJET%\Plugins\ChellesChevaux"
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert ^(ou tourne encore sans fenetre^) : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)
if not exist "%PLUGIN%\Compiler_le_plugin.bat" (
    echo Introuvable : "%PLUGIN%\Compiler_le_plugin.bat"
    pause
    exit /b 1
)
echo ===== Compilation du plugin ChellesChevaux =====
call "%PLUGIN%\Compiler_le_plugin.bat"
echo.
echo TERMINE. Ouvrez Unreal, montez sur un cheval (E), puis changez de tenue avec K.
pause
