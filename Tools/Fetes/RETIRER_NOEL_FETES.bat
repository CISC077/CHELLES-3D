@echo off
rem ------------------------------------------------------------------
rem  Retour en arriere : remet le plugin ChellesFetes d'avant Noel (05/12/2026)
rem  (fichiers *.avant_calendrier), puis le recompile. Unreal FERME.
rem ------------------------------------------------------------------
setlocal
set "PROJET=%~dp0..\.."
for %%I in ("%PROJET%") do set "PROJET=%%~fI"
set "PLUGIN=%PROJET%\Plugins\ChellesFetes"
set "SRC=%PLUGIN%\Source\ChellesFetes"
if not exist "%PLUGIN%\Fetes.txt.avant_calendrier" (
    echo Pas de sauvegarde .avant_calendrier : rien a remettre.
    pause
    exit /b 1
)
copy /y "%PLUGIN%\Fetes.txt.avant_calendrier" "%PLUGIN%\Fetes.txt" >nul
copy /y "%PLUGIN%\ChellesFetes.uplugin.avant_calendrier" "%PLUGIN%\ChellesFetes.uplugin" >nul
copy /y "%SRC%\ChellesFetes.Build.cs.avant_calendrier" "%SRC%\ChellesFetes.Build.cs" >nul
copy /y "%SRC%\Public\FetesChelles.h.avant_calendrier" "%SRC%\Public\FetesChelles.h" >nul
copy /y "%SRC%\Private\FetesChelles.cpp.avant_calendrier" "%SRC%\Private\FetesChelles.cpp" >nul
copy /y "%SRC%\Private\ChellesFetesModule.cpp.avant_calendrier" "%SRC%\Private\ChellesFetesModule.cpp" >nul
if not exist "%PLUGIN%\Sauvegarde_Noel" mkdir "%PLUGIN%\Sauvegarde_Noel"
move /y "%SRC%\Private\NoelFete.cpp" "%PLUGIN%\Sauvegarde_Noel\" >nul 2>nul
move /y "%SRC%\Private\FetesRelais.cpp" "%PLUGIN%\Sauvegarde_Noel\" >nul 2>nul
move /y "%SRC%\Public\FetesRelais.h" "%PLUGIN%\Sauvegarde_Noel\" >nul 2>nul
echo Anciens fichiers remis (les fichiers de Noel sont dans Plugins\ChellesFetes\Sauvegarde_Noel).
echo Compilation de l'ancienne version...
call "%PLUGIN%\Compiler_le_plugin.bat"
