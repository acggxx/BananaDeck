@echo off
setlocal EnableExtensions
chcp 65001 >nul
title BananaDeck PC Agent (demo)
cd /d "%~dp0"

if not exist "%~dp0BananaDeck-PC.exe" goto :source
echo [BananaDeck] 演示模式（独立运行，无需安装 Python）
"%~dp0BananaDeck-PC.exe" --demo %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" (
  echo.
  echo [BananaDeck] 演示模式异常退出（错误码 %RC%）。
)
echo.
echo [BananaDeck] 演示模式已退出。
pause
exit /b %RC%

:source
call :findpy
if not defined PY (
  echo.
  echo [BananaDeck] 未找到 BananaDeck-PC.exe，也未找到 Python 3。
  echo 请使用完整发布包：解压 BananaDeck-PC-1.0.0.zip 后双击 BananaDeck-PC-demo.bat。
  pause
  exit /b 1
)
echo [BananaDeck] 未找到独立 exe，使用源码模式: %PY% %PYARG%
"%PY%" %PYARG% -u bananadeck_pc.py --demo %*
if errorlevel 1 (
  echo.
  echo [BananaDeck] 演示模式异常退出（错误码 %errorlevel%）。
)
echo.
echo [BananaDeck] 演示模式已退出。
pause
exit /b 0

:findpy
set "PY="
set "PYARG="
py -3 -c "import sys" >nul 2>nul
if not errorlevel 1 (
  set "PY=py"
  set "PYARG=-3"
  goto :eof
)
python -c "import sys" >nul 2>nul
if not errorlevel 1 (
  set "PY=python"
  goto :eof
)
python3 -c "import sys" >nul 2>nul
if not errorlevel 1 (
  set "PY=python3"
  goto :eof
)
goto :eof
