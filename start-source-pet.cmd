@echo off
setlocal
if not defined WHALEMAID_WSL_SESSIONS set "WHALEMAID_WSL_SESSIONS=\\wsl.localhost\Ubuntu-22.04\home\max81\.codex\sessions"
set "PATH=%~dp0..\build-deps\ucrt64\bin;C:\WORK\msys2\ucrt64\bin;%PATH%"
cd /d "%~dp0build-preview"
start "" "%~dp0build-preview\WhaleMaidPet.exe"
