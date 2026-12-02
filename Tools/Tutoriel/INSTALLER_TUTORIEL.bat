@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - bouton TUTORIEL du menu (02/12/2026)
rem  1) recopie Tutoriel.txt dans le plugin ChellesMenu
rem  2) compile le plugin ChellesMenu
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem  Pour changer le texte : Plugins\ChellesMenu\Tutoriel.txt (Bloc-notes),
rem  puis relancez ce fichier.
rem ------------------------------------------------------------------
setlocal
set "PROJET=%~dp0..\.."

echo.
echo === TUTORIEL : recopie du texte dans le plugin ===
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0generer_tutoriel.ps1"
if errorlevel 1 (
    echo Le texte n'a pas pu etre recopie : le plugin garde le texte d'avant.
    echo La compilation continue quand meme.
)

echo.
echo === TUTORIEL : compilation du plugin ChellesMenu ===
call "%PROJET%\Plugins\ChellesMenu\Compiler_le_plugin.bat"
