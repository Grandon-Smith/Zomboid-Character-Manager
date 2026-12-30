@echo off
setlocal
set "task=%~1"
if not defined task set "task=all"
if /i "%task%"=="help" goto help
if /i "%task%"=="build" goto setup
if /i "%task%"=="test" goto setup
if /i "%task%"=="run" goto setup
if /i "%task%"=="all" goto setup
echo Unknown command: "%task%"
call :help
exit /b 2

:setup
pushd "%~dp0"
if not "%errorlevel%"=="0" exit /b 1
call :compiler
if not "%errorlevel%"=="0" goto failed
if not exist dist mkdir dist
if not exist dist goto failed
if /i "%task%"=="test" goto testOnly
call :build
if not "%errorlevel%"=="0" goto failed
if /i "%task%"=="run" goto run
if /i "%task%"=="all" goto testOnly
goto success

:testOnly
call :test
if not "%errorlevel%"=="0" goto failed
goto success

:run
start "" "%CD%\dist\ZomboidManager.exe"
if not "%errorlevel%"=="0" goto failed
goto success

:success
popd
exit /b 0

:failed
echo Command failed.
popd
exit /b 1

:compiler
rem Reuse an existing x64 Visual Studio developer environment.
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" goto findCompiler
where cl.exe >nul 2>&1
if not errorlevel 1 exit /b 0

:findCompiler
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%vswhere%" goto missingCompiler
set "vsroot="
for /f "usebackq delims=" %%I in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%I"
if not defined vsroot goto missingCompiler
if not exist "%vsroot%\Common7\Tools\VsDevCmd.bat" goto missingCompiler
call "%vsroot%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
if not "%errorlevel%"=="0" exit /b 1
rem Developer setup can change the current directory.
cd /d "%~dp0"
where cl.exe >nul 2>&1
if not "%errorlevel%"=="0" goto missingCompiler
exit /b 0

:missingCompiler
echo Microsoft C++ Build Tools were not found.
echo Install Visual Studio Build Tools with Desktop development with C++,
echo including the MSVC x64/x86 tools and Windows SDK, then retry.
exit /b 1

:build
echo Building dist\ZomboidManager.exe...
cl /nologo /TC /std:c11 /utf-8 /W3 /O2 /MT /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS src\main.c /Fo:dist\main.obj /Fe:dist\ZomboidManager.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib bcrypt.lib comctl32.lib
exit /b %errorlevel%

:test
echo Building model and JSON tests...
cl /nologo /TC /std:c11 /utf-8 /W3 /MT /D_CRT_SECURE_NO_WARNINGS tests\model.c /Fo:dist\model-test.obj /Fe:dist\model-test.exe
if not "%errorlevel%"=="0" exit /b 1
echo Running model and JSON tests...
dist\model-test.exe
if not "%errorlevel%"=="0" exit /b 1
echo Building Windows UI tests...
cl /nologo /TC /std:c11 /utf-8 /W3 /MT /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS tests\ui.c /Fo:dist\ui-test.obj /Fe:dist\ui-test.exe /link /SUBSYSTEM:CONSOLE user32.lib gdi32.lib shell32.lib bcrypt.lib comctl32.lib
if not "%errorlevel%"=="0" exit /b 1
echo Running Windows UI tests...
dist\ui-test.exe
exit /b %errorlevel%

:help
echo Usage: build.cmd [all ^| build ^| test ^| run ^| help]
echo   all    Build the application and run automated tests (default).
echo   build  Build dist\ZomboidManager.exe.
echo   test   Compile and run model, JSON, and Windows UI tests.
echo   run    Build the application and launch it.
echo   help   Show these commands.
exit /b 0
