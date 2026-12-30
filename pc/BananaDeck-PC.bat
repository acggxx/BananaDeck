@echo off
setlocal EnableExtensions
chcp 65001 >nul
title BananaDeck PC Agent
cd /d "%~dp0"

if not exist "%~dp0BananaDeck-PC.exe" goto :source
echo [BananaDeck] 独立运行（无需安装 Python）
"%~dp0BananaDeck-PC.exe" %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" (
  echo.
  echo [BananaDeck] 电脑端异常退出（错误码 %RC%）。
)
echo.
echo [BananaDeck] 电脑端已退出。
pause
exit /b %RC%

:source
call :findpy
if not defined PY (
  echo.
  echo [BananaDeck] 未找到 BananaDeck-PC.exe，也未找到 Python 3。
  echo 请使用完整发布包：解压 BananaDeck-PC-1.0.0.zip 后双击 BananaDeck-PC.bat（内置独立 exe，无需 Python）。
  echo 若从源码运行，请先安装 Python 3.9+ 并执行：pip install -r requirements.txt
  pause
  exit /b 1
)
echo [BananaDeck] 未找到独立 exe，使用源码模式: %PY% %PYARG%
"%PY%" %PYARG% -u bananadeck_pc.py %*
if errorlevel 1 (
  echo.
  echo [BananaDeck] 电脑端异常退出（错误码 %errorlevel%）。源码模式需先执行 pip install -r requirements.txt
)
echo.
echo [BananaDeck] 电脑端已退出。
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
