@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - SON DE VOITURE DE COURSE (02/12/2026)
rem  Les voitures que l'on conduit sonnent comme une voiture de course :
rem  demarreur, coup de gaz a l'allumage, moteur qui monte dans les tours,
rem  8 vitesses, petarades, et crissement des pneus au derapage.
rem  Compile le plugin ChellesSonCourse. La carte Rachid n'est pas modifiee.
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem ------------------------------------------------------------------
setlocal

set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "PLUGIN=%PROJET%\Plugins\ChellesSonCourse"

tasklist /fi "imagename eq UE4Editor.exe" | find /i "UE4Editor.exe" >nul
if not errorlevel 1 (
    echo Unreal est ouvert : fermez-le d'abord, puis relancez ce fichier.
    pause
    exit /b 1
)

if not exist "%PLUGIN%\ChellesSonCourse.uplugin" (
    echo Dossier introuvable : "%PLUGIN%"
    pause
    exit /b 1
)

echo.
echo ===== Compilation du plugin ChellesSonCourse (1 a 5 minutes) =====
echo (a la fin, appuyez sur une touche quand il affiche TERMINE)
call "%PLUGIN%\Compiler_le_plugin.bat"
if errorlevel 1 (
    echo.
    echo ECHEC : le journal est dans "%PLUGIN%\Journal_compilation.txt"
    pause
    exit /b 1
)

echo.
echo ==================================================================
echo  TERMINE. Ouvrez le projet CHELLES 3D et faites Play.
echo  Montez dans une voiture (touche F) : demarreur puis VROOOM.
echo  Accelerez a fond, levez le pied (petarades), derapez ou
echo  freinez fort (crissement des pneus). Klaxon : H.
echo.
echo  Console (touche au-dessus de Tab) :
echo      Chelles.SonCourse          etat (regime, rapport, derapage)
echo      Chelles.SonCourse 0 / 1    couper / remettre
echo      Chelles.SonCourse Relire   relit les reglages
echo  Reglages : %PLUGIN%\SonCourse.txt
echo  Volume : OPTIONS ^> AUDIO ^> VEHICULES
echo ==================================================================
pause
exit /b 0
