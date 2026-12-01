@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - Cycle jour/nuit RAPIDE + meteo au hasard (01/12)
rem   - la nuit revient toutes les 10 minutes (6 min de jour + 4 min de nuit)
rem   - le temps change toutes les 5 minutes : soleil, pluie, neige, tempete (vent + neige)
rem   - meme heure et meme temps pour tous les joueurs (horloge du serveur)
rem  Reglages : Plugins\ChellesMeteo\Meteo.txt (Bloc-notes, pas besoin de recompiler)
rem  Fermez Unreal avant de lancer ce fichier (double-clic). 3 a 8 minutes.
rem ------------------------------------------------------------------
setlocal

set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"

if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Unreal 4.27 introuvable dans "%UE%".
    set /p "UE=Collez le dossier d'installation d'Unreal 4.27 puis Entree : "
)
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Toujours introuvable. Abandon.
    pause
    exit /b 1
)

tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)

echo.
echo === 1/2 Compilation de la meteo (cycle rapide + meteo au hasard) ===
call :COMPILER ChellesMeteo || goto :ECHEC

echo.
echo === 2/2 Compilation de la pluie (elle suit maintenant la meteo au hasard) ===
call :COMPILER ChellesPluie || goto :ECHEC

echo.
echo ==================================================================
echo  TERMINE. Ouvrez CHELLES 3D et faites Play.
echo  La nuit arrive au bout de 6 minutes de jeu, puis toutes les 10 minutes.
echo  Pour tester tout de suite, console (touche au-dessus de Tab) :
echo    Chelles.Meteo Heure 21       il fait nuit tout de suite
echo    Chelles.Meteo Temps Tempete  tempete de neige (ou Soleil, Pluie, Neige)
echo    Chelles.Meteo Auto           retour au cycle normal
echo    Chelles.Meteo Info           heure et temps actuels
echo ==================================================================
pause
exit /b 0

:COMPILER
set "NOM=%~1"
set "PLUGIN=%PROJET%\Plugins\%NOM%"
set "SORTIE=%TEMP%\%NOM%_Compile"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019
set "RESULTAT=%errorlevel%"
for /f "delims=" %%F in ('dir /b /s /o-d "%APPDATA%\Unreal Engine\AutomationTool\Logs\UBT-UE4*-Win64-*.txt" 2^>nul') do (
    copy /y "%%F" "%PLUGIN%\Journal_compilation.txt" >nul
    goto :JOURNAL_OK
)
:JOURNAL_OK
if not "%RESULTAT%"=="0" exit /b 1
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
exit /b 0

:ECHEC
echo.
echo ECHEC de la compilation de %NOM%. Erreurs :
if exist "%PROJET%\Plugins\%NOM%\Journal_compilation.txt" findstr /i /c:": error" "%PROJET%\Plugins\%NOM%\Journal_compilation.txt"
echo.
echo Envoyez une photo de ce message a Claude.
echo Pour revenir a l'ancienne meteo : Tools\CycleRapide\REMETTRE_ANCIENNE_METEO.bat
pause
exit /b 1
