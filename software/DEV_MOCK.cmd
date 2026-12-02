@echo off
cd /d "%~dp0.."
title Hullabaloo dev server MOCK (close this window to stop)
echo %date% %time% DEV_MOCK.cmd started >> dev_log.txt
if not exist "software\.venv\Scripts\python.exe" (
  echo software\.venv is missing: run software\SETUP.cmd first. >> dev_log.txt
  echo software\.venv is missing: run software\SETUP.cmd first.
  pause
  exit /b 1
)
"software\.venv\Scripts\python.exe" software\dev.py --mock %*
if exist dev_stopped.flag (
  del dev_stopped.flag
  echo %date% %time% stopped with the Shut down button >> dev_log.txt
  exit
)
echo %date% %time% dev.py exited with code %errorlevel% >> dev_log.txt
echo.
echo The dev server stopped (code %errorlevel%). See dev_log.txt.
pause
