@echo off
setlocal
set "PS_SCRIPT=%~dp0diagnose-monitor.ps1"
if not exist "%PS_SCRIPT%" (
    echo Local diagnose-monitor.ps1 not found, downloading latest script...
    set "PS_SCRIPT=%TEMP%\gpro-diagnose-monitor.ps1"
    powershell -NoProfile -ExecutionPolicy Bypass -Command "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/lingjiameng/MiMonitorTool/main/tools/diagnose-monitor.ps1' -OutFile '%TEMP%\gpro-diagnose-monitor.ps1' -UseBasicParsing"
    if errorlevel 1 (
        echo Failed to download diagnose-monitor.ps1. Please keep diagnose-monitor.ps1 and this .bat in the same folder.
        pause
        exit /b 1
    )
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%PS_SCRIPT%"
if errorlevel 1 (
    echo.
    echo Script exited with error code %ERRORLEVEL%.
    pause
)
endlocal
