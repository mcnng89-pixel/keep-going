@echo off
cd /d "%~dp0"
where node >nul 2>nul || set "PATH=%ProgramFiles%\nodejs;%PATH%"
if not exist key.txt echo  首次使用请按网页向导填写 API Key。
echo.
echo  Keep Going - open in browser:  http://127.0.0.1:8081
echo.
node dsagent.js
pause
