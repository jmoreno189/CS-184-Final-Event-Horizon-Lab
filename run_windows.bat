@echo off
if exist build\Release\EventHorizonLab.exe (
  start "" build\Release\EventHorizonLab.exe
  exit /b 0
)
if exist build\EventHorizonLab.exe (
  start "" build\EventHorizonLab.exe
  exit /b 0
)
echo Executable not found. Run build_windows.bat first.
exit /b 1
