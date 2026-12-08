@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - 07/12/2026 : trottinette pilotable (modele achete par Rachid, Bureau\TROTINETTE 3D).
rem  E pour monter / descendre, Z (ou fleche haut) accelerer, S freiner, H klaxon, souris = camera.
rem  1) ajoute au plugin ChellesVolVoiture la trottinette (joueur visible debout dessus, camera en diagonale
rem     au-dessus, vitesse max) et le recompile
rem  2) importe la trottinette dans /Game/Chelles/Trottinette (Unreal sans la carte) + Blueprint enfant de la Horo
rem  3) VolVoiture.txt (1 trottinette derriere la mairie + garees au bord des rues), DefaultGame.ini (jeu complet)
rem  La carte n'est PAS modifiee. Fermez Unreal avant de lancer ce fichier (double-clic).
rem ------------------------------------------------------------------
setlocal
set "ICI=%~dp0"
cd /d "%~dp0..\.."
set "PROJET=%CD%"
set "UE=C:\Program Files\Epic Games\UE_4.27\Engine\Binaries\Win64\UE4Editor-Cmd.exe"
set "SRC=Plugins\ChellesVolVoiture\Source\ChellesVolVoiture"
set "CPP=%SRC%\Private\VolVoitureChelles.cpp"
set "HORO=%SRC%\Private\HoroChelles.cpp"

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
if not exist "%ICI%Modeles\SM_Trottinette_Carrosserie.fbx" (
    echo Les fichiers de la trottinette manquent dans "%ICI%Modeles".
    pause
    exit /b 1
)
if not exist "%ICI%Code\TrottinetteChelles.cpp" (
    echo Le code de la trottinette manque dans "%ICI%Code".
    pause
    exit /b 1
)

rem ---- Sauvegardes
for /f %%d in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HH\hmm"') do set "DT=%%d"
set "SAUV=%ICI%Sauvegardes\%DT%"
mkdir "%SAUV%\Binaries" >nul 2>nul
xcopy /e /i /y "Plugins\ChellesVolVoiture\Binaries" "%SAUV%\Binaries" >nul
copy /y "%CPP%" "%SAUV%\VolVoitureChelles.cpp" >nul
copy /y "%HORO%" "%SAUV%\HoroChelles.cpp" >nul
copy /y "Plugins\ChellesVolVoiture\VolVoiture.txt" "%SAUV%\VolVoiture.txt" >nul
copy /y "Config\DefaultGame.ini" "%SAUV%\DefaultGame.ini" >nul
echo Sauvegardes dans : %SAUV%

rem ---- 1) Code + compilation
echo.
echo === 1/2 : plugin ChellesVolVoiture (1 a 5 minutes) ===
powershell -NoProfile -ExecutionPolicy Bypass -File "%ICI%patch_horo.ps1" "%HORO%"
if errorlevel 1 goto code_rate
powershell -NoProfile -ExecutionPolicy Bypass -File "%ICI%patch_code.ps1" "%CPP%"
if errorlevel 1 goto code_rate
copy /y "%ICI%Code\TrottinetteChelles.h" "%SRC%\Public\TrottinetteChelles.h" >nul
copy /y "%ICI%Code\TrottinetteChelles.cpp" "%SRC%\Private\TrottinetteChelles.cpp" >nul
if not exist "Plugins\ChellesVolVoiture\Trottinette.txt" copy /y "%ICI%Code\Trottinette.txt" "Plugins\ChellesVolVoiture\Trottinette.txt" >nul

call "Plugins\ChellesVolVoiture\Compiler_le_plugin.bat" <nul
if errorlevel 1 goto compil_ratee
if not exist "Plugins\ChellesVolVoiture\Binaries\Win64\UE4Editor-ChellesVolVoiture.dll" goto compil_ratee

rem ---- 2) Import de la trottinette (commandlet, sans la carte : peu de memoire)
echo.
echo === 2/2 : import de la trottinette (2 a 5 minutes) ===
if exist "%ICI%importer_trottinette.log" del "%ICI%importer_trottinette.log"
rem 08/12 : Unreal lit mal un chemin de script avec des espaces : on lance une copie depuis %TEMP%
set "TROTTINETTE_ICI=%ICI%"
set "SCRIPT_TEMP=%TEMP%\importer_trottinette_chelles.py"
copy /y "%ICI%importer_trottinette.py" "%SCRIPT_TEMP%" >nul
for %%S in ("%SCRIPT_TEMP%") do set "SCRIPT_COURT=%%~sS"
"%UE%" "%PROJET%\FPS_Chelles.uproject" -run=pythonscript -script=%SCRIPT_COURT% -unattended -nosplash -nop4 >nul
findstr /c:"Etape terminee" "%ICI%importer_trottinette.log" >nul 2>nul
if errorlevel 1 (
    if exist "%ICI%importer_trottinette.log" type "%ICI%importer_trottinette.log"
    echo.
    echo ECHEC de l'import de la trottinette. Envoyez ce message a Claude.
    pause
    exit /b 1
)
type "%ICI%importer_trottinette.log"

echo.
echo TERMINE. Lancez le jeu : la trottinette est derriere la mairie, a cote des motos, et parfois garee au bord des rues.
echo E pour monter / descendre, Z accelerer, S freiner, H klaxon. Reglages : Plugins\ChellesVolVoiture\Trottinette.txt
echo Pour l'enlever : C:\Users\CISCO\Documents\Unreal Projects\CHELLES 3D\Tools\Trottinette\RETIRER_TROTTINETTE.bat
pause
exit /b 0

:code_rate
copy /y "%SAUV%\VolVoitureChelles.cpp" "%CPP%" >nul
copy /y "%SAUV%\HoroChelles.cpp" "%HORO%" >nul
echo Rien n'a ete change. Envoyez ce message a Claude.
pause
exit /b 1

:compil_ratee
copy /y "%SAUV%\VolVoitureChelles.cpp" "%CPP%" >nul
copy /y "%SAUV%\HoroChelles.cpp" "%HORO%" >nul
del /q "%SRC%\Public\TrottinetteChelles.h" >nul 2>nul
del /q "%SRC%\Private\TrottinetteChelles.cpp" >nul 2>nul
xcopy /e /i /y "%SAUV%\Binaries" "Plugins\ChellesVolVoiture\Binaries" >nul
echo La compilation a echoue : le code d'avant est remis, le jeu reste comme avant.
echo Envoyez a Claude le message d'erreur (journal : Plugins\ChellesVolVoiture\Journal_compilation.txt).
pause
exit /b 1
