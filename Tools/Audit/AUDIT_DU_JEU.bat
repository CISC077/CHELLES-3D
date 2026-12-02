@echo off
rem ------------------------------------------------------------------
rem  CHELLES 3D - AUDIT DU JEU (02/12/2026)
rem  Ne modifie rien. Cherche : plugins a compiler, touches en double,
rem  fichiers manquants. Rapport : Tools\Audit\AUDIT_DU_JEU.txt
rem ------------------------------------------------------------------
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0audit_du_jeu.ps1"
if exist "%~dp0AUDIT_DU_JEU.txt" start "" "%~dp0AUDIT_DU_JEU.txt"
pause
