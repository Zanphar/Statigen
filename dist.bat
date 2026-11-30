@echo off
rem Packages a release: everything in bin\ -> dist\statigen-<version>-<platform>.zip
rem
rem   dist.bat
rem
rem The version is read from src\common.hpp, the same constant `statigen
rem --version` prints, and the packaged binary is asked to confirm it, so an
rem archive can never be named after a version it does not contain.
setlocal enabledelayedexpansion
pushd "%~dp0"

rem ------------------------------------------------------------------ version
set "VERSION="
for /f tokens^=2delims^=^" %%v in ('findstr /c:"kVersion = " src\common.hpp') do set "VERSION=%%v"
if not defined VERSION (
    echo error: could not read kVersion from src\common.hpp 1>&2
    goto fail
)

rem ----------------------------------------------------------------- platform
set "PLATFORM=windows-x64"
if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "PLATFORM=windows-arm64"
if /i "%PROCESSOR_ARCHITECTURE%"=="x86" if not defined PROCESSOR_ARCHITEW6432 set "PLATFORM=windows-x86"

set "NAME=statigen-%VERSION%-%PLATFORM%"
set "STAGE=dist\%NAME%"
set "ARCHIVE=dist\%NAME%.zip"

rem ---------------------------------------------------------------- preflight
if not exist "bin" goto missing_bin
if not exist "bin\README.md" goto missing_bin
if not exist "bin\CHANGES.md" goto missing_bin
if not exist "bin\LICENSE.md" goto missing_bin
if not exist "bin\statigen.exe" goto missing_cli

rem Refuse to ship a stale binary under a new version number.
bin\statigen.exe --version | findstr /c:" %VERSION%" >nul
if errorlevel 1 goto stale_cli

rem ------------------------------------------------------------------- stage
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%" 2>nul
if not exist "%STAGE%" (
    echo error: could not create %STAGE% 1>&2
    goto fail
)

set /a COUNT=0
for %%f in (bin\*) do (
    if /i not "%%~xf"==".pdb" (
        copy /y "%%~ff" "%STAGE%\" >nul
        if errorlevel 1 goto copy_failed
        set /a COUNT+=1
    )
)
if %COUNT%==0 (
    echo error: bin\ contains no files to package 1>&2
    goto fail
)

rem ----------------------------------------------------------------- archive
if not exist "dist" mkdir "dist"
if exist "%ARCHIVE%" del /q "%ARCHIVE%"
rem Windows' bsdtar writes forward-slash entry names, which every extractor
rem accepts; Compress-Archive stores backslashes, which non-Windows unzip reads
rem as part of the file name. Prefer the system tar, keep PowerShell as fallback.
rem The full path is used so a shell that started this batch cannot shadow tar.
set "ZTAR=%SystemRoot%\System32\tar.exe"
set "ZIP_OK="
if exist "%ZTAR%" (
    "%ZTAR%" -a -c -f "%ARCHIVE%" -C dist "%NAME%"
    if not errorlevel 1 set "ZIP_OK=1"
)
if not defined ZIP_OK (
    powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path '%STAGE%' -DestinationPath '%ARCHIVE%' -Force" >nul 2>nul
    if errorlevel 1 (
        echo error: could not create %ARCHIVE% 1>&2
        goto fail
    )
)

for %%A in ("%ARCHIVE%") do set "SIZE=%%~zA"
rmdir /s /q "%STAGE%"

echo Statigen %VERSION%
echo   platform %PLATFORM%
echo   archive  %ARCHIVE%
echo   contents %COUNT% files from bin\, !SIZE! bytes

popd
endlocal
exit /b 0

:missing_bin
echo error: bin\ is incomplete; build the executables and keep README.md, CHANGES.md and LICENSE.md there 1>&2
goto fail

:missing_cli
echo error: bin\statigen.exe is missing; run build.bat 1>&2
goto fail

:stale_cli
echo error: bin\statigen.exe does not report version %VERSION%; rebuild with build.bat --all 1>&2
goto fail

:copy_failed
echo error: could not copy bin\ contents into %STAGE% 1>&2
goto fail

:fail
popd
endlocal
exit /b 1
