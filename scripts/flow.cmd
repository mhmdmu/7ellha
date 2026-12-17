@echo off
rem Runs flow.sh with the bash that ships with Git for Windows (not WSL bash).
setlocal
for /f "delims=" %%i in ('git --exec-path') do set "GITEXEC=%%i"
set "GITEXEC=%GITEXEC:/=\%"
"%GITEXEC%\..\..\..\bin\bash.exe" "%~dp0flow.sh" %*
