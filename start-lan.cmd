@echo off
setlocal
where node.exe >nul 2>&1
if errorlevel 1 (
    echo BattleDash needs Node.js 20 or newer. Install Node.js, then run this file again.
    pause
    exit /b 1
)
node "%~dp0server\relay.mjs" --host 0.0.0.0
set "BattleDashExit=%errorlevel%"
if not "%BattleDashExit%"=="0" pause
exit /b %BattleDashExit%
