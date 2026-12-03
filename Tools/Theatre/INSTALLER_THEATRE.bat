@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - Ambiance de theatre (03/12)
rem   Le public, les trois coups, la musique, les applaudissements...
rem   a l'endroit du cube Cube282 (salle en bois). Ca change tout le temps.
rem  Fermez Unreal avant de lancer ce fichier (double-clic). 2 a 5 minutes.
rem ------------------------------------------------------------------
setlocal

set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "UE=C:\Program Files\Epic Games\UE_4.27"
set "NOM=ChellesTheatre"
set "PLUGIN=%PROJET%\Plugins\%NOM%"

rem Le plugin attend dans Tools\Theatre\ChellesTheatre : on le met dans Plugins (vos reglages Theatre.txt sont gardes)
if exist "%~dp0%NOM%\%NOM%.uplugin" (
    if exist "%PLUGIN%\Theatre.txt" copy /y "%PLUGIN%\Theatre.txt" "%TEMP%\Theatre.txt.garde" >nul
    xcopy /e /i /y "%~dp0%NOM%" "%PLUGIN%" >nul
    if exist "%TEMP%\Theatre.txt.garde" move /y "%TEMP%\Theatre.txt.garde" "%PLUGIN%\Theatre.txt" >nul
)

if not exist "%PLUGIN%\%NOM%.uplugin" (
    echo Le dossier "%PLUGIN%" est introuvable.
    pause
    exit /b 1
)
if not exist "%PLUGIN%\Sons\Public_Murmure.wav" (
    echo ATTENTION : les sons ne sont pas dans "%PLUGIN%\Sons".
)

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
echo === Compilation du theatre (1 a 5 minutes) ===
set "SORTIE=%TEMP%\%NOM%_Compile"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019
if errorlevel 1 goto :ECHEC
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"

echo.
echo ==================================================================
echo  TERMINE. Ouvrez CHELLES 3D, faites Play et allez dans la salle en bois.
echo  Le cube Cube282 devient invisible : le son part de lui.
echo  Console (touche au-dessus de Tab) :
echo    Chelles.Theatre            ou en est le spectacle
echo    Chelles.Theatre Suivant    musique suivante
echo    Chelles.Theatre Coups      les trois coups
echo  Reglages : %PLUGIN%\Theatre.txt
echo  Votre musique : copiez un .wav dans %PLUGIN%\Sons\Musique
echo ==================================================================
pause
exit /b 0

:ECHEC
echo.
echo ECHEC de la compilation. Envoyez une photo du message d'erreur ci-dessus.
echo Rien n'est casse : le reste du jeu fonctionne comme avant.
pause
exit /b 1
