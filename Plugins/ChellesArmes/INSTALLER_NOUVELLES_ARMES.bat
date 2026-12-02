@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - Nouvelles armes et equipements (02/12/2026)
rem  Compile les 2 plugins modifies : ChellesArmes puis ChellesRaccourcis (roue des armes).
rem  Fermez Unreal avant de lancer ce fichier (double-clic).
rem  Appuyez sur une touche quand chaque compilation dit TERMINE.
rem ------------------------------------------------------------------
setlocal
set "PLUGINS=%~dp0.."

echo.
echo ===== 1/2 : plugin ChellesArmes (armes, aile, reanimateur, fourgon) =====
call "%PLUGINS%\ChellesArmes\Compiler_le_plugin.bat"
if errorlevel 1 (
    echo.
    echo ChellesArmes n'a pas compile : envoyez a Claude le fichier
    echo %PLUGINS%\ChellesArmes\Journal_compilation.txt
    pause
    exit /b 1
)

echo.
echo ===== 2/2 : plugin ChellesRaccourcis (roue des armes) =====
call "%PLUGINS%\ChellesRaccourcis\Compiler_le_plugin.bat"
if errorlevel 1 (
    echo.
    echo ChellesRaccourcis n'a pas compile : envoyez a Claude le fichier
    echo %PLUGINS%\ChellesRaccourcis\Journal_compilation.txt
    pause
    exit /b 1
)

echo.
echo ===== TOUT EST PRET. Ouvrez CHELLES 3D et jouez. =====
echo  Nouvelles armes : roue des armes ou touche 3.
echo  Aile : saute puis ESPACE en l'air.   Fourgon : F9.
pause
