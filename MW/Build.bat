@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || goto :fail
if /i "%VSCMD_ARG_TGT_ARCH%"=="x86" if /i "%VisualStudioVersion%"=="18.0" goto :check
set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :fallback
rem Execute vswhere directly, avoiding cmd /c nested quote parsing in FOR /F.
set "VSOUT=%TEMP%\MWWeatherVS_%RANDOM%_%RANDOM%.txt"
"%VSWHERE%" -latest -prerelease -products * -version "[18.0,19.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%VSOUT%"
if exist "%VSOUT%" set /p "VSROOT=" < "%VSOUT%"
if exist "%VSOUT%" del /q "%VSOUT%" >nul 2>&1
if defined VSROOT if exist "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" goto :native
:fallback
set "VSROOT="
for %%E in (Insiders Community Professional Enterprise BuildTools) do if not defined VSROOT if exist "%ProgramFiles%\Microsoft Visual Studio\18\%%E\VC\Auxiliary\Build\vcvars32.bat" set "VSROOT=%ProgramFiles%\Microsoft Visual Studio\18\%%E"
if not defined VSROOT goto :missing
:native
echo Visual Studio: "%VSROOT%"
call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat"
if errorlevel 1 goto :fail
:check
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x86" goto :fail
where cl.exe >nul 2>&1 || goto :fail
if not exist "src\MW_WeatherControl.c" goto :fail
if not exist "bin" mkdir "bin"
if errorlevel 1 goto :fail
cl /nologo /utf-8 /O2 /W4 /LD "src\MW_WeatherControl.c" /Fo:"bin\MW_WeatherControl.obj" /link /MACHINE:X86 /OUT:"bin\MW_WeatherControl.asi" kernel32.lib user32.lib advapi32.lib gdi32.lib
if errorlevel 1 goto :fail
copy /y "MW_WeatherControl.ini" "bin\MW_WeatherControl.ini" >nul
if errorlevel 1 goto :fail
echo Built bin\MW_WeatherControl.asi
pause
exit /b 0
:missing
echo Visual Studio 2026 with x86 C++ tools not found. Install Desktop development with C++.
:fail
echo BUILD FAILED
pause
exit /b 1
