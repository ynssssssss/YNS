@echo off
setlocal
set "engine=%~dp0build\ynsc\agent.exe"
if /i "%~1"=="search" goto agent
if /i "%~1"=="catalog" goto agent
if /i "%~1"=="serve" goto agent
if /i "%~1"=="direct" goto agent
if /i "%~1"=="test" if /i "%~3"=="--changed" if exist "%engine%" goto check
if /i "%~1"=="check" if exist "%engine%" goto check
:driver
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0yns.ps1" %*
exit /b %errorlevel%
:check
"%engine%" %*
if "%errorlevel%"=="42" goto driver
exit /b %errorlevel%
:agent
if exist "%engine%" goto start
call "%~dp0ynsc.cmd" agent
if errorlevel 1 exit /b 1
:start
"%engine%" %*
exit /b %errorlevel%
