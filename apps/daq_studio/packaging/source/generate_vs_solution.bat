@echo off
rem Generates build\openDAQStudio.sln for Visual Studio and opens it.
rem Optional: generate_vs_solution.bat C:\Qt\6.8.3\msvc2022_64
chcp 65001 >nul
if "%~1"=="" (
  powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\generate_vs_solution.ps1"
) else (
  powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\generate_vs_solution.ps1" -QtDir "%~1"
)
if errorlevel 1 exit /b 1
pause
