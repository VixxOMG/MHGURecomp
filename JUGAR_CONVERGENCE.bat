@echo off
rem Lanzador de MHGU Convergence (build del fork, entorno aislado en run\).
rem Llama a convergence-tools\launch.ps1; no toca la instalacion ni los saves reales.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0convergence-tools\launch.ps1" %*
if errorlevel 1 pause
