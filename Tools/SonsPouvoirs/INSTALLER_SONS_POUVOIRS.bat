@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - Installe les sons du vol et des pouvoirs (plugin ChellesSonsPouvoirs).
rem  Fermez Unreal avant (double-clic sur ce fichier).
rem  Reglages ensuite dans : Plugins\ChellesSonsPouvoirs\SonsPouvoirs.txt
rem ------------------------------------------------------------------
set "PLUGIN=%~dp0..\..\Plugins\ChellesSonsPouvoirs"
if not exist "%PLUGIN%\ChellesSonsPouvoirs.uplugin" (
    echo Le dossier Plugins\ChellesSonsPouvoirs est introuvable.
    pause
    exit /b 1
)
echo Compilation du plugin des sons du vol et des pouvoirs...
call "%PLUGIN%\Compiler_le_plugin.bat"
