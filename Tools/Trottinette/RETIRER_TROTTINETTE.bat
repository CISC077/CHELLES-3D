@echo off
rem CHELLES 3D - 07/12/2026 : enleve la trottinette du jeu (sans recompiler, sans toucher a la carte).
rem Remet VolVoiture.txt comme avant la trottinette (copie VolVoiture.txt.avant_trottinette).
rem Le code reste dans le plugin mais ne sert plus a rien sans trottinette.
setlocal
cd /d "%~dp0..\.."
if exist "Plugins\ChellesVolVoiture\VolVoiture.txt.avant_trottinette" (
    copy /y "Plugins\ChellesVolVoiture\VolVoiture.txt.avant_trottinette" "Plugins\ChellesVolVoiture\VolVoiture.txt" >nul
    echo Trottinette enlevee. Relancez la partie.
) else (
    echo La trottinette n'etait pas installee.
)
pause
