@echo off
rem ------------------------------------------------------------------
rem  FETES DU CALENDRIER + NOEL - CHELLES 3D (05/12/2026)
rem  Double-clic, Unreal et le jeu FERMES.
rem   1. verifie qu'aucune DLL du plugin n'est bloquee
rem   2. compile le plugin Plugins\ChellesFetes (1 a 5 minutes)
rem   3. cree les materiaux lumineux, importe les musiques de Noel et les grelots
rem      du traineau dans /Game/Chelles/Fetes, regle le packaging (1 a 3 minutes)
rem  La carte Rachid n'est PAS modifiee.
rem  Journal : Tools\Fetes\installer_fetes.log
rem  Retour en arriere : Tools\Fetes\RETIRER_NOEL_FETES.bat
rem ------------------------------------------------------------------
setlocal
title Installation des fetes du calendrier (Noel)

set "UE=C:\Program Files\Epic Games\UE_4.27"
set "ICI=%~dp0"
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "PLUGIN=%PROJET%\Plugins\ChellesFetes"

if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Unreal 4.27 introuvable dans "%UE%".
    set /p "UE=Collez le dossier d'installation d'Unreal 4.27 (ex: D:\Epic Games\UE_4.27) puis Entree : "
)
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Toujours introuvable. Abandon.
    pause
    exit /b 1
)

echo.
echo ===== 1/3 Verification : Unreal et le jeu doivent etre fermes...
for %%P in (UE4Editor.exe UE4Editor-Cmd.exe UnrealHeaderTool.exe FPS_Chelles.exe VehicleGame.exe CrashReportClient.exe ShaderCompileWorker.exe) do (
    tasklist /fi "imagename eq %%P" | find /i "%%P" >nul
    if not errorlevel 1 (
        echo.
        echo   %%P est encore ouvert. Fermez Unreal / le jeu, attendez 10 secondes, puis relancez ce fichier.
        echo   Si vous ne voyez rien d'ouvert : Gestionnaire des taches ^(Ctrl+Maj+Echap^), terminez %%P.
        pause
        exit /b 1
    )
)
rem La DLL du plugin peut rester bloquee apres une fermeture d'Unreal : on essaie de la renommer.
if exist "%PLUGIN%\Binaries\Win64\UE4Editor-ChellesFetes.dll" (
    ren "%PLUGIN%\Binaries\Win64\UE4Editor-ChellesFetes.dll" "UE4Editor-ChellesFetes.dll.test" 2>nul
    if not exist "%PLUGIN%\Binaries\Win64\UE4Editor-ChellesFetes.dll.test" (
        echo.
        echo   La DLL du plugin est BLOQUEE par un programme encore ouvert.
        echo   Redemarrez le PC, puis relancez ce fichier sans ouvrir Unreal.
        pause
        exit /b 1
    )
    ren "%PLUGIN%\Binaries\Win64\UE4Editor-ChellesFetes.dll.test" "UE4Editor-ChellesFetes.dll"
)
echo   OK, rien n'est bloque.

echo.
echo ===== 2/3 Compilation du plugin ChellesFetes (1 a 5 minutes)...
set "SORTIE=%TEMP%\ChellesFetes_Compile"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\ChellesFetes.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019
set "RESULTAT=%errorlevel%"
for /f "delims=" %%F in ('dir /b /s /o-d "%APPDATA%\Unreal Engine\AutomationTool\Logs\UBT-UE4*-Win64-*.txt" 2^>nul') do (
    copy /y "%%F" "%PLUGIN%\Journal_compilation.txt" >nul
    goto journal_copie
)
:journal_copie
if not "%RESULTAT%"=="0" (
    echo.
    echo ===== ERREURS - journal complet : Plugins\ChellesFetes\Journal_compilation.txt =====
    if exist "%PLUGIN%\Journal_compilation.txt" findstr /i /c:": error" /c:": fatal error" "%PLUGIN%\Journal_compilation.txt"
    echo.
    echo ECHEC de la compilation. Rien n'est casse : l'ancienne version du plugin reste en place.
    echo Dites-le a Claude (il peut lire le journal tout seul).
    pause
    exit /b 1
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
echo   Plugin ChellesFetes compile.

echo.
echo ===== 3/3 Materiaux lumineux, musiques de Noel et packaging (1 a 3 minutes)...
rem Le chemin du projet contient des espaces : on passe par un petit relais dans %%TEMP%%
set "RELAIS=%TEMP%\chelles_fetes_relais.py"
> "%RELAIS%" echo exec(open(r"%ICI%installer_fetes.py", encoding="utf-8").read())
"%UE%\Engine\Binaries\Win64\UE4Editor-Cmd.exe" "%PROJET%\FPS_Chelles.uproject" -run=pythonscript -script="%RELAIS%" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nosplash -stdout > "%ICI%installer_fetes_unreal.log" 2>&1

echo.
echo ===== Resultat =====
if exist "%ICI%installer_fetes.log" (
    type "%ICI%installer_fetes.log"
) else (
    echo Le journal installer_fetes.log n'a pas ete cree : voir %ICI%installer_fetes_unreal.log
)
echo.
echo ------------------------------------------------------------------
echo  Ouvrez CHELLES 3D et faites Play : en decembre c'est NOEL tout le mois.
echo  Touche N = couper / remettre la musique de Noel.
echo  Reglages (Bloc-notes) : %PLUGIN%\Fetes.txt
echo  Console (touche a gauche du 1) : Chelles.Fetes Info / Noel / Mois / Auto
echo ------------------------------------------------------------------
pause
