@echo off
setlocal enabledelayedexpansion
title Revenir avant les SERVEURS V8.1 - CHELLES 3D
rem  Remet les fichiers *.avant_reseau81 a leur place, puis recompile ChellesMenu.
cd /d "%~dp0"
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "N=0"
for /r "%PROJET%\Plugins\ChellesMenu\Source" %%F in (*.avant_reseau81) do (
    set "ORIG=%%~dpnF"
    copy /y "%%F" "!ORIG!" >nul
    echo  remis : !ORIG!
    set /a N+=1
)
for %%F in ("%PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat.avant_reseau81" "%PROJET%\Tools\ServeurVPS\VPS\installer_serveur.sh.avant_reseau81" "%PROJET%\Tools\ServeurVPS\ListeParties\liste_parties.py.avant_reseau81") do (
    if exist "%%~F" (
        copy /y "%%~F" "%%~dpnF" >nul
        echo  remis : %%~dpnF
        set /a N+=1
    )
)
echo  %N% fichier(s) remis.
echo  Lance maintenant : %PROJET%\Tools\Reseau81\INSTALLER_RESEAU_V81.bat
pause
