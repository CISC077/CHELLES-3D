@echo off
title CHELLES 3D - Installation des SONS DES MONSTRES
rem =====================================================================
rem  SONS DES MONSTRES (29/11/2026) - UN SEUL FICHIER A LANCER
rem  1. Fermez Unreal.   2. Double-cliquez ici.   3. Attendez la fin.
rem  Ce fichier :
rem    a) ajoute les sons de voix (HumanVocalizations) a l'export du jeu
rem       dans Config\DefaultGame.ini (une sauvegarde est faite avant)
rem    b) compile le plugin Plugins\ChellesSonsMonstres
rem  Reglages des sons : Plugins\ChellesSonsMonstres\SonsMonstres.txt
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
if not exist "%PROJET%\Plugins\ChellesSonsMonstres\ChellesSonsMonstres.uplugin" (
    echo Plugin introuvable : %PROJET%\Plugins\ChellesSonsMonstres
    pause
    exit /b 1
)

set "INI=%PROJET%\Config\DefaultGame.ini"
findstr /L /C:"/Game/HumanVocalizations/HumanMaleB" "%INI%" >nul
if errorlevel 1 (
    echo.
    echo ===== Ajout des sons a l'export du jeu ^(DefaultGame.ini^) =====
    copy /y "%INI%" "%INI%.avant_sons_monstres" >nul
    >>"%INI%" echo.
    >>"%INI%" echo ; ---- Sons des monstres ^(plugin ChellesSonsMonstres^) - ajoute le 2026-11-29
    >>"%INI%" echo [/Script/UnrealEd.ProjectPackagingSettings]
    >>"%INI%" echo +DirectoriesToAlwaysCook=^(Path="/Game/HumanVocalizations/HumanMaleB"^)
    >>"%INI%" echo +DirectoriesToAlwaysCook=^(Path="/Game/HumanVocalizations/HumanMaleC"^)
    >>"%INI%" echo +DirectoriesToAlwaysCook=^(Path="/Game/HumanVocalizations/HumanMaleD"^)
    >>"%INI%" echo +DirectoriesToAlwaysCook=^(Path="/Game/HumanVocalizations/HumanFemaleA"^)
    echo OK ^(sauvegarde : DefaultGame.ini.avant_sons_monstres^)
) else (
    echo Les sons sont deja dans l'export du jeu.
)

echo.
echo ===== Compilation du plugin ChellesSonsMonstres =====
call "%PROJET%\Plugins\ChellesSonsMonstres\Compiler_le_plugin.bat"
