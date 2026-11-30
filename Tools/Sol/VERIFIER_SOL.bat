@echo off
chcp 65001 >nul
title CHELLES 3D - Verifier le sol (herbe, terre, gravier)
rem =====================================================================
rem  VERIFIER LE SOL (30/11/2026, agent Terrain) - Unreal FERME, double-clic.
rem  LECTURE SEULE : la carte Rachid n'est pas modifiee.
rem  Unreal s'ouvre puis se ferme tout seul (2 a 5 minutes).
rem  Resultat : Tools\Sol\verifier_sol.log
rem =====================================================================
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)
echo Unreal s'ouvre, regarde le sol puis se ferme. Ne touchez a rien...
copy /y "%PROJET%\Tools\Sol\verifier_sol.py" "%TEMP%\chelles_verifier_sol.py" >nul
set "CHELLES_QUITTER=1"
start "" /wait "%UE%\Engine\Binaries\Win64\UE4Editor.exe" "%PROJET%\FPS_Chelles.uproject" -ExecutePythonScript="%TEMP%\chelles_verifier_sol.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -nosplash -log="verifier_sol_unreal.log"
echo.
type "%PROJET%\Tools\Sol\verifier_sol.log"
echo.
echo Journal : Tools\Sol\verifier_sol.log
pause
