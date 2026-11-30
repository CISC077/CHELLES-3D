@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - Ambiance sonore du quartier (30/11)
rem   - les passants discutent entre eux de temps en temps (ChellesParoles)
rem   - des rafales de vent soufflent de temps en temps (ChellesAmbiance)
rem  Fermez Unreal avant de lancer ce fichier (double-clic). 5 a 10 minutes.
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
echo === 1/3 Compilation des paroles des passants (discussions) ===
call :COMPILER ChellesParoles || goto :ECHEC

echo.
echo === 2/3 Compilation de l'ambiance (rafales de vent) ===
call :COMPILER ChellesAmbiance || goto :ECHEC

echo.
echo === 3/3 Fabrication des voix des passants (nouvelles phrases) ===
powershell -NoProfile -ExecutionPolicy Bypass -File "%PROJET%\Plugins\ChellesParoles\Outils\Generer_les_voix.ps1"

echo.
echo ==================================================================
echo  TERMINE. Ouvrez CHELLES 3D et faites Play.
echo  Pour tester tout de suite, ouvrez la console (touche au-dessus de Tab) puis :
echo    Chelles.Discussion        deux passants proches discutent
echo    Chelles.Ambiance Rafale   un coup de vent
echo ==================================================================
pause
exit /b 0

:COMPILER
set "NOM=%~1"
set "PLUGIN=%PROJET%\Plugins\%NOM%"
set "SORTIE=%TEMP%\%NOM%_Compile"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019
if errorlevel 1 exit /b 1
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
exit /b 0

:ECHEC
echo.
echo ECHEC de la compilation de %NOM%. Envoyez une photo du message d'erreur ci-dessus.
echo Le jeu garde l'ancienne version de ce plugin (rien n'est casse).
pause
exit /b 1
