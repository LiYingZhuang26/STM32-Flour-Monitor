@echo off
set PY=D:\desktopRJ\python\python.exe
set SC=%~dp0tools\gizwits_control.py

:menu
cls
echo ==========================================
echo        面粉厂环境监测 - 云端控制面板
echo ==========================================
echo    1. 开 RGB 灯
echo    2. 关 RGB 灯
echo    3. 开风扇
echo    4. 关风扇
echo    5. 开加湿器
echo    6. 关加湿器
echo    7. 查看设备状态
echo    0. 退出
echo ==========================================
set /p choice=请输入数字后按回车:

if "%choice%"=="1" "%PY%" "%SC%" led on
if "%choice%"=="2" "%PY%" "%SC%" led off
if "%choice%"=="3" "%PY%" "%SC%" fan on
if "%choice%"=="4" "%PY%" "%SC%" fan off
if "%choice%"=="5" "%PY%" "%SC%" humi on
if "%choice%"=="6" "%PY%" "%SC%" humi off
if "%choice%"=="7" "%PY%" "%SC%"
if "%choice%"=="0" exit /b

echo.
echo 已发送，请等 5~10 秒看开发板反应。
pause
goto menu
