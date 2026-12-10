@echo off
chcp 65001 >nul
title 面粉厂环境监测 - 网页控制台
cd /d "%~dp0"
echo ==================================================
echo   正在启动网页控制台，请不要关闭这个黑窗口
echo   关闭窗口 = 停止服务
echo ==================================================
echo.

rem 端口 8000 若被上一次残留的进程占用，先结束它，避免"网页连不上"
for /f "tokens=5" %%a in ('netstat -ano ^| findstr /r /c:"LISTENING" ^| findstr ":8000"') do (
    echo 发现 8000 端口被进程 %%a 占用，正在结束...
    taskkill /f /pid %%a >nul 2>&1
)
timeout /t 1 >nul

python "tools\gizwits_web.py"
if errorlevel 1 (
    echo.
    echo [错误] 未能启动。请确认已安装 Python 3 并勾选了 "Add Python to PATH"
    echo        首次使用先执行: pip install -r requirements.txt
)
pause
