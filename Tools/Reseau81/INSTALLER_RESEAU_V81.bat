@echo off
setlocal enabledelayedexpansion
title Installer les SERVEURS (multijoueur V8.1) - CHELLES 3D
rem ------------------------------------------------------------------
rem  08/12/2026. A lancer UNE fois, double-clic, Unreal FERME. 3 a 8 minutes.
rem  Remet le multijoueur bien visible :
rem   - bouton SERVEURS dans le menu d'accueil ET dans le menu Echap
rem   - LISTE DES SERVEURS : serveur officiel en tete + tous les serveurs des joueurs
rem   - REJOINDRE (s'il reste une place) ou REGARDER (spectateur, sans jouer)
rem   - CREER MON SERVEUR : Internet ou maison, public (par defaut) ou prive
rem  Ce fichier compile seulement le plugin ChellesMenu.
rem  Les fichiers sources sont deja en place. Copies d'avant : *.avant_reseau81
rem  Pour revenir en arriere : Tools\Reseau81\RETOUR_AVANT_RESEAU81.bat
rem ------------------------------------------------------------------
cd /d "%~dp0"
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"

set "UE=C:\Program Files\Epic Games\UE_4.27"
for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\4.27" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do set "UE=%%b"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
    echo  Unreal 4.27 introuvable dans "%UE%". Dis-le a Claude.
    pause
    exit /b 1
)

:attendre_unreal
tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo.
    echo  Unreal est ouvert : ENREGISTRE ton travail, ferme Unreal, puis appuie sur une touche.
    pause >nul
    goto attendre_unreal
)

echo.
echo  ===== compilation du plugin ChellesMenu, ne ferme pas cette fenetre =====
set "NOM=ChellesMenu"
set "PLUGIN=%PROJET%\Plugins\%NOM%"
set "SORTIE=%TEMP%\Chelles_Compile_%NOM%"
if exist "%SORTIE%" rmdir /s /q "%SORTIE%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%PLUGIN%\%NOM%.uplugin" -Package="%SORTIE%" -TargetPlatforms=Win64 -Rocket -VS2019 > "%PLUGIN%\Journal_compilation_complet.txt" 2>&1
if errorlevel 1 (
    echo.
    echo  ECHEC de la compilation : le plugin garde son ancienne version.
    findstr /i /c:": error" /c:": fatal error" "%PLUGIN%\Journal_compilation_complet.txt"
    echo  Dis-le a Claude, il lit Plugins\ChellesMenu\Journal_compilation_complet.txt
    pause
    exit /b 1
)
xcopy /e /i /y "%SORTIE%\Binaries" "%PLUGIN%\Binaries" >nul
xcopy /e /i /y "%SORTIE%\Intermediate" "%PLUGIN%\Intermediate" >nul
rmdir /s /q "%SORTIE%"
> "%~dp0Dernier_essai.txt" echo ChellesMenu compile OK %date% %time%

echo.
echo  TERMINE. Ouvre CHELLES 3D, fais Play :
echo   - menu du jeu (ou Echap en partie) : bouton SERVEURS
echo   - LISTE DES SERVEURS : clic sur un serveur = jouer, REGARDER = voir sans jouer
echo   - CREER MON SERVEUR : OU = Internet ou maison, ACCES = public ou prive
echo  Attention : dans Unreal (Play), le jeu est en mode DEMO, donc Internet est grise.
echo  Internet marche dans le jeu exporte (V8.1).
pause
exit /b 0
