@echo off
rem Packages the source distribution: src\, tests\, assets\, tools\, the example
rem site, the build scripts and the documentation ->
rem dist\statigen-<version>-source.zip
rem
rem   dist2.bat
rem
rem No compiled output is included, so the archive builds from scratch with
rem build.bat or build.sh. The version is read from src\common.hpp, the same
rem constant `statigen --version` prints.
setlocal enabledelayedexpansion
pushd "%~dp0"

rem ------------------------------------------------------------------ version
set "VERSION="
for /f tokens^=2delims^=^" %%v in ('findstr /c:"kVersion = " src\common.hpp') do set "VERSION=%%v"
if not defined VERSION (
    echo error: could not read kVersion from src\common.hpp 1>&2
    goto fail
)

set "NAME=statigen-%VERSION%-source"
set "STAGE=dist\%NAME%"
set "ARCHIVE=dist\%NAME%.zip"

rem ---------------------------------------------------------------- preflight
if not exist "src" goto missing_source
if not exist "tests" goto missing_source
if not exist "assets" goto missing_source
if not exist "assets\statigen.ico" goto missing_source
if not exist "tools" goto missing_source
if not exist "CMakeLists.txt" goto missing_source
if not exist "build.bat" goto missing_source
if not exist "release.sh" goto missing_source
if not exist "bin\README.md" goto missing_docs
if not exist "bin\CHANGES.md" goto missing_docs
if not exist "bin\LICENSE.md" goto missing_docs
where robocopy >nul 2>nul
if errorlevel 1 goto no_robocopy

rem ------------------------------------------------------------------- stage
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%" 2>nul
if not exist "%STAGE%" (
    echo error: could not create %STAGE% 1>&2
    goto fail
)

rem robocopy excludes build output and debug files as it copies, so no deletion
rem pass is needed afterwards. Exit codes below 8 mean success (1 = copied).
rem /r:1 /w:1 keeps one locked file from stalling the run for minutes.
robocopy "src" "%STAGE%\src" /e /xd build .cache .git /xf *.pdb *.o *.obj *.exe .DS_Store Thumbs.db /r:1 /w:1 /nfl /ndl /njh /njs /np >nul
if errorlevel 8 goto copy_failed
robocopy "tests" "%STAGE%\tests" /e /xd build .cache .git /xf *.pdb *.o *.obj *.exe .DS_Store Thumbs.db /r:1 /w:1 /nfl /ndl /njh /njs /np >nul
if errorlevel 8 goto copy_failed
robocopy "assets" "%STAGE%\assets" /e /xd build .cache .git /xf *.pdb *.o *.obj *.exe .DS_Store Thumbs.db /r:1 /w:1 /nfl /ndl /njh /njs /np >nul
if errorlevel 8 goto copy_failed
robocopy "tools" "%STAGE%\tools" /e /xd build .cache .git /xf *.pdb *.o *.obj *.exe .DS_Store Thumbs.db /r:1 /w:1 /nfl /ndl /njh /njs /np >nul
if errorlevel 8 goto copy_failed
if exist "examples" (
    robocopy "examples" "%STAGE%\examples" /e /xd build .cache .git /xf *.pdb *.o *.obj *.exe .DS_Store Thumbs.db /r:1 /w:1 /nfl /ndl /njh /njs /np >nul
    if errorlevel 8 goto copy_failed
)

rem The documentation sits with the binaries in bin\; a source archive should
rem have it at the root, next to CMakeLists.txt.
for %%f in (CMakeLists.txt build.sh build.bat release.sh) do (
    copy /y "%%f" "%STAGE%\" >nul
    if errorlevel 1 goto copy_failed
)
for %%f in (README.md CHANGES.md LICENSE.md) do (
    copy /y "bin\%%f" "%STAGE%\" >nul
    if errorlevel 1 goto copy_failed
)

rem Count with cmd itself: the shell that started this batch may put its own
rem programmes on PATH, and Git Bash's sh.exe/utils would shadow real ones.
set /a COUNT=0
for /r "%STAGE%" %%f in (*) do set /a COUNT+=1
if "%COUNT%"=="0" (
    echo error: nothing to package 1>&2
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
echo   archive  %ARCHIVE%
echo   contents %COUNT% files from src\, tests\, assets\, tools\, examples\ and the build scripts, !SIZE! bytes

popd
endlocal
exit /b 0

:missing_source
echo error: src\, tests\, assets\, tools\ or the build scripts are missing; run dist2.bat from the project root 1>&2
goto fail

:missing_docs
echo error: bin\README.md, bin\CHANGES.md and bin\LICENSE.md are required; the documentation lives in bin\ 1>&2
goto fail

:no_robocopy
echo error: robocopy is required to stage the source tree 1>&2
goto fail

:copy_failed
echo error: could not copy the source tree into %STAGE% 1>&2
goto fail

:fail
popd
endlocal
exit /b 1
