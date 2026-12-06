@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - 06/12/2026 : les Bugatti prennent le son des jet-skis.
rem  Recompile seulement le plugin ChellesSonCourse.
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem  Pour revenir en arriere : RETOUR_SON_BUGATTI.bat (meme dossier).
rem ------------------------------------------------------------------
setlocal
cd /d "%~dp0..\.."

tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)
tasklist /fi "imagename eq UnrealBuildTool.exe" | find /i "UnrealBuildTool.exe" >nul
if not errorlevel 1 (
    echo Une autre compilation est deja en cours : attendez qu'elle finisse, puis relancez ce fichier.
    pause
    exit /b 1
)

findstr /c:"MettreAJourJetski" "Plugins\ChellesSonCourse\Source\ChellesSonCourse\Private\SonCourse.cpp" >nul
if errorlevel 1 (
    echo Le nouveau code n'est pas en place dans Plugins\ChellesSonCourse. Abandon.
    pause
    exit /b 1
)

echo Les Bugatti vont prendre le son des jet-skis...
call "Plugins\ChellesSonCourse\Compiler_le_plugin.bat"
