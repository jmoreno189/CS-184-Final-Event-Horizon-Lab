@echo off
setlocal

where cmake >nul 2>nul
if errorlevel 1 (
  echo CMake was not found. Install CMake and make sure it is on PATH.
  exit /b 1
)

where git >nul 2>nul
if errorlevel 1 (
  echo Git was not found. Install Git for Windows and reopen this terminal.
  exit /b 1
)

cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM:STRING=3.5
if errorlevel 1 exit /b 1

cmake --build build --config Release
if errorlevel 1 exit /b 1

ctest --test-dir build -C Release --output-on-failure
if errorlevel 1 (
  echo.
  echo The executable built, but one or more physics smoke tests failed.
  exit /b 1
)

echo.
echo Build and physics tests complete.
echo Run with: run_windows.bat
endlocal
