@echo off
rem Cuts a release from cmd: bumps the version everywhere it is written down,
rem turns the Unreleased changelog section into a dated version heading, then
rem rebuilds both executables and packages the archive.
rem
rem   release.bat 1.1.0      an explicit version
rem   release.bat patch      patch, minor or major, from the current version
rem   release.bat --dry-run patch  show the planned bump; edit, build and package nothing
rem
rem The version of record is kVersion in src/common.hpp; this script keeps
rem CMakeLists.txt, both Windows resource scripts and CHANGES.md in step with it.
rem After the bump it runs build.bat --all and dist.bat, matching release.sh.
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"
pushd "%SCRIPT_DIR%" || exit /b 1

set "DRY_RUN="
for %%A in (%*) do (
    if /I "%%~A"=="--dry-run" set "DRY_RUN=1"
    if /I "%%~A"=="-h" set "DRY_RUN=1"
    if /I "%%~A"=="--help" set "DRY_RUN=1"
)

where powershell >nul 2>&1
if errorlevel 1 (
    echo error: powershell was not found on PATH 1>&2
    popd
    exit /b 1
)

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\release.ps1" %*
set "CODE=%ERRORLEVEL%"
if not "%CODE%"=="0" goto finish
if defined DRY_RUN goto finish

echo.
echo Building both executables ...
call "%SCRIPT_DIR%build.bat" --all
if errorlevel 1 (
    echo error: build failed 1>&2
    set "CODE=1"
    goto finish
)

echo.
echo Packaging the release ...
call "%SCRIPT_DIR%dist.bat"
if errorlevel 1 (
    echo error: packaging failed 1>&2
    set "CODE=1"
)

:finish
popd
exit /b %CODE%
