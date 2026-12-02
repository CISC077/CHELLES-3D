@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - RYTHME (02/12/2026)
rem  Niveau 3 de "rendre le jeu plus addictif" : reapparition en 3 s,
rem  ELIMINE / series, evenements surprise (largage, brouillard,
rem  adrenaline), ecran de fin de manche.
rem  Compile le nouveau plugin ChellesRythme.
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem ------------------------------------------------------------------
setlocal

set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"

tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)

echo.
echo ===== Plugin ChellesRythme (reapparition, kills, evenements) =====
call "%PROJET%\Plugins\ChellesRythme\Compiler_le_plugin.bat" SANSPAUSE
if errorlevel 1 (
    echo.
    echo ECHEC : le journal est dans "%PROJET%\Plugins\ChellesRythme\Journal_compilation.txt"
    pause
    exit /b 1
)

echo.
echo ==================================================================
echo  TERMINE. Ouvrez le projet CHELLES 3D et faites Play :
echo  mourez : vous revenez en 3 s. Eliminez un ennemi : ELIMINE.
echo  Test : console (touche au-dessus de Tab)
echo      Chelles.Rythme Largage   /   Chelles.Rythme Adrenaline
echo  Reglages : %PROJET%\Plugins\ChellesRythme\Rythme.txt
echo.
echo  Pour le serveur VPS (Unreal et le jeu fermes) :
echo      %PROJET%\Tools\ServeurVPS\2_CREER_LE_SERVEUR.bat
echo      puis %PROJET%\Tools\ServeurVPS\4_METTRE_A_JOUR_LE_VPS.bat
echo ==================================================================
pause
exit /b 0
