@echo off
setlocal
if exist build rmdir /s /q build
call build_windows.bat
endlocal
