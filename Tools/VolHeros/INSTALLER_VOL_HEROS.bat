@echo off
rem ------------------------------------------------------------------
rem  VOL DES HEROS - CHELLES 3D (06/12/2026)
rem  Tout le pack SuperheroFlight (vol, animations, effets, sons) pour TOUS
rem  les personnages qui volent.
rem  Double-clic, Unreal et le jeu FERMES.
rem   1. verifie que rien n'est ouvert
rem   2. met la petite retouche de ChellesPouvoirs (copie de l'ancien fichier gardee)
rem   3. compile Plugins\ChellesVolHeros puis Plugins\ChellesPouvoirs (2 a 8 minutes)
rem  Aucun Blueprint ni la carte Rachid ne sont modifies.
rem  Reglages ensuite : Plugins\ChellesVolHeros\VolHeros.txt
rem ------------------------------------------------------------------
setlocal
title Installation du vol des heros (pack SuperheroFlight pour tous)

set "UE=C:\Program Files\Epic Games\UE_4.27"
set "ICI=%~dp0"
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "JOURNAL=%ICI%installer_vol_heros.log"
echo Installation du vol des heros %date% %time% > "%JOURNAL%"

if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Unreal 4.27 introuvable dans "%UE%".
    set /p "UE=Collez le dossier d'installation d'Unreal 4.27 (ex: D:\Epic Games\UE_4.27) puis Entree : "
)
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo Toujours introuvable. Abandon.
    pause
    exit /b 1
)
if not exist "%PROJET%\Plugins\ChellesVolHeros\ChellesVolHeros.uplugin" (
    echo Le dossier Plugins\ChellesVolHeros est introuvable. Abandon.
    pause
    exit /b 1
)

echo.
echo ===== 1/3 Verification : Unreal et le jeu doivent etre fermes...
for %%P in (UE4Editor.exe UE4Editor-Cmd.exe UnrealHeaderTool.exe FPS_Chelles.exe CrashReportClient.exe ShaderCompileWorker.exe) do (
    tasklist /fi "imagename eq %%P" | find /i "%%P" >nul
    if not errorlevel 1 (
        echo.
        echo   %%P est encore ouvert. Fermez Unreal / le jeu, attendez 10 secondes, puis relancez ce fichier.
        echo   Si vous ne voyez rien d'ouvert : Gestionnaire des taches ^(Ctrl+Maj+Echap^), terminez %%P.
        pause
        exit /b 1
    )
)
echo   OK, rien n'est ouvert.

echo.
echo ===== 2/3 Retouche de ChellesPouvoirs (le pack ajoute ne bloque plus l'ENVOL)...
set "SRC=%PROJET%\Plugins\ChellesPouvoirs\Source\ChellesPouvoirs\Private\PouvoirsChelles.cpp"
if not exist "%SRC%.avant_vol_heros" copy /y "%SRC%" "%SRC%.avant_vol_heros" >nul
copy /y "%ICI%PouvoirsChelles.cpp.vol_heros" "%SRC%" >nul
echo   OK (ancien fichier : PouvoirsChelles.cpp.avant_vol_heros)
echo Retouche ChellesPouvoirs OK >> "%JOURNAL%"

echo.
echo ===== 3/3 Compilation (2 a 8 minutes, ne fermez pas cette fenetre)...
call :compiler ChellesVolHeros || goto echec
call :compiler ChellesPouvoirs || goto echec

echo.
echo ------------------------------------------------------------------
echo  TERMINE. Ouvrez CHELLES 3D, faites Play, sautez puis ESPACE en l'air.
echo  En vol : MAJ GAUCHE = vol rapide, ALT = esquive, CLIC DROIT = viser,
echo           PAGE HAUT / PAGE BAS = 5 styles de vol, CTRL = descendre / se poser.
echo  Reglages (Bloc-notes) : %PROJET%\Plugins\ChellesVolHeros\VolHeros.txt
echo  Console (touche a gauche du 1) : Chelles.VolHeros
echo ------------------------------------------------------------------
echo TERMINE OK >> "%JOURNAL%"
pause
exit /b 0

:echec
echo.
echo ECHEC de la compilation. Rien n'est casse : les anciennes versions restent en place.
echo Dites-le a Claude (il peut lire les journaux tout seul).
echo ECHEC >> "%JOURNAL%"
pause
exit /b 1

:compiler
set "NOM=%~1"
set "PLUGIN=%PROJET%\Plugins\%NOM%"
echo.
echo   --- %NOM% ---
if exist "%PLUGIN%\Binaries\Win64\UE4Editor-%NOM%.dll" (
    ren "%PLUGIN%\Binaries\Win64\UE4Editor-%NOM%.dll" "UE4Editor-%NOM%.dll.test" 2>nul
    if not exist "%PLUGIN%\Binaries\Win64\UE4Editor-%NOM%.dll.test" (
        echo   La DLL de %NOM% est BLOQUEE par un programme encore ouvert. Redemarrez le PC puis relancez.
        echo DLL bloquee %NOM% >> "%JOURNAL%"
        exit /b 1
    )
    ren "%PLUGIN%\Binaries\Win64\UE4Editor-%NOM%.dll.test" "UE4Editor-%NOM%.dll"
)
set "SORTIE=%TEMP%\%NOM%_Compile"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019
set "RESULTAT=%errorlevel%"
for /f "delims=" %%F in ('dir /b /s /o-d "%APPDATA%\Unreal Engine\AutomationTool\Logs\UBT-UE4*-Win64-*.txt" 2^>nul') do (
    copy /y "%%F" "%PLUGIN%\Journal_compilation.txt" >nul
    goto journal_%NOM%
)
:journal_ChellesVolHeros
:journal_ChellesPouvoirs
if not "%RESULTAT%"=="0" (
    echo.
    echo   ===== ERREURS %NOM% - journal complet : Plugins\%NOM%\Journal_compilation.txt =====
    if exist "%PLUGIN%\Journal_compilation.txt" findstr /i /c:": error" /c:": fatal error" "%PLUGIN%\Journal_compilation.txt"
    echo Compilation %NOM% ECHEC >> "%JOURNAL%"
    exit /b 1
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
echo   %NOM% compile.
echo Compilation %NOM% OK >> "%JOURNAL%"
exit /b 0
