@echo off
rem  Remet les fichiers d'avant le cycle rapide (copies .avant_cycle_rapide), puis recompile.
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord.
    pause
    exit /b 1
)
for %%F in (
 "Plugins\ChellesMeteo\Meteo.txt"
 "Plugins\ChellesMeteo\Source\ChellesMeteo\Private\MeteoChelles.cpp"
 "Plugins\ChellesMeteo\Source\ChellesMeteo\Public\MeteoChelles.h"
 "Plugins\ChellesPluie\Source\ChellesPluie\Private\PluieChelles.cpp"
 "Plugins\ChellesPluie\Source\ChellesPluie\Public\PluieChelles.h"
) do (
    if exist "%PROJET%\%%~F.avant_cycle_rapide" copy /y "%PROJET%\%%~F.avant_cycle_rapide" "%PROJET%\%%~F" >nul && echo Remis : %%~F
)
call "%~dp0INSTALLER_CYCLE_RAPIDE.bat"
