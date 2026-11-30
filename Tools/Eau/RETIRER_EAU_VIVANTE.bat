@echo off
title CHELLES 3D - Remettre l'ancienne eau
rem =====================================================================
rem  Remet l'ancienne eau (plate) de la riviere et du lac dans la map Rachid.
rem  Fermez Unreal, double-cliquez ici, attendez "TERMINE".
rem  Pour arreter aussi la flottaison : Plugins\ChellesEau\Eau.txt -> Active=Non
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
set "ICI=%PROJET%\Tools\Eau"
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)
copy /y "%ICI%\eau_vivante.py" "%TEMP%\chelles_eau_vivante.py" >nul
set "CHELLES_QUITTER=1"
set "CHELLES_EAU_MODE=RETIRER"
start "" /wait "%UE%\Engine\Binaries\Win64\UE4Editor.exe" "%PROJET%\FPS_Chelles.uproject" -ExecutePythonScript="%TEMP%\chelles_eau_vivante.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -nosplash -log="eau_vivante_unreal.log"
echo.
type "%ICI%\eau_vivante.log"
pause
exit /b 0
