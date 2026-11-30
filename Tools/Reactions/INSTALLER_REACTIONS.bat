@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - Installe les reactions aux tirs (plugin ChellesReactions).
rem  Passants : blesses, tombent, se relevent en colere (jamais morts).
rem  Vehicules : fument, prennent feu au 2e tir, puis explosent.
rem  Fermez Unreal avant (double-clic sur ce fichier).
rem  Reglages ensuite dans : Plugins\ChellesReactions\Reactions.txt
rem ------------------------------------------------------------------
set "PLUGIN=%~dp0..\..\Plugins\ChellesReactions"
if not exist "%PLUGIN%\ChellesReactions.uplugin" (
    echo Le dossier Plugins\ChellesReactions est introuvable.
    pause
    exit /b 1
)
echo Compilation du plugin des reactions aux tirs...
call "%PLUGIN%\Compiler_le_plugin.bat"
echo.
echo Pour le MULTIJOUEUR sur le serveur VPS, lancez ensuite :
echo   Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat  puis  Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
pause
