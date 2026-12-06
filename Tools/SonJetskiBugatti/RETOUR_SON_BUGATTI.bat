@echo off
rem  Remet l'ancien son de course sur les Bugatti (sans recompiler) :
rem  il suffit de vider la ligne SonJetski dans Plugins\ChellesSonCourse\SonCourse.txt
setlocal
cd /d "%~dp0..\.."
powershell -NoProfile -Command "(Get-Content -Encoding UTF8 'Plugins\ChellesSonCourse\SonCourse.txt') -replace '^SonJetski\s*=.*$','SonJetski =' | Set-Content -Encoding UTF8 'Plugins\ChellesSonCourse\SonCourse.txt'"
echo Fait : les Bugatti ont de nouveau le son de course. Relancez la partie.
pause
