@echo off
rem Builds the self-contained Statigen executables without CMake.
rem   build.bat              -> bin\statigen.exe        (command line)
rem   build.bat --gui        -> bin\statigen-studio.exe (native GUI)
rem   build.bat --all        -> both
rem
rem Set CXX to use another compiler and EXTRA_LDFLAGS for extra link flags.
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"
pushd "%SCRIPT_DIR%" || exit /b 1
if not exist "bin" mkdir "bin"

if not defined CXX set "CXX=g++"

set "CORE_SRC=src\common.cpp src\config.cpp src\markdown.cpp src\highlight.cpp src\template.cpp src\site.cpp src\server.cpp src\scaffold.cpp src\themes.cpp"
set "GUI_SRC=src\gui\main.cpp src\gui\window.cpp src\gui\controller.cpp src\gui\draw.cpp"
set "PLATFORM_LIBS=-lws2_32 -lshell32"
set "GUI_PLATFORM_LIBS=-lws2_32 -lgdiplus -lcomctl32 -lshell32 -lole32"

where "%CXX%" >nul 2>&1
if errorlevel 1 (
    echo error: %CXX% was not found on PATH
    popd
    exit /b 1
)

if /i "%~1"=="--help" goto help
if /i "%~1"=="-h" goto help
if /i "%~1"=="--gui" goto gui
if /i "%~1"=="--all" goto all

call :sync_docs

call :build_cli "%~1"
if errorlevel 1 goto fail
goto done

:gui
call :sync_docs
call :build_gui "%~2"
if errorlevel 1 goto fail
goto done

:all
call :sync_docs
call :build_cli "bin\statigen.exe"
if errorlevel 1 goto fail
call :build_gui "bin\statigen-studio.exe"
if errorlevel 1 goto fail
goto done

:help
echo Builds the self-contained Statigen executables without CMake.
echo.
echo   build.bat              -^> bin\statigen.exe        (command line)
echo   build.bat --gui        -^> bin\statigen-studio.exe (native GUI)
echo   build.bat --all        -^> both
echo.
echo Set CXX to choose the compiler and EXTRA_LDFLAGS to add link flags.
goto done

:build_cli
setlocal
set "OUT=%~1"
if not defined OUT set "OUT=bin\statigen.exe"
echo compiling %OUT% with %CXX% ...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -o "%OUT%" src\main.cpp %CORE_SRC% assets/statigen.rc -static -static-libgcc -static-libstdc++ %PLATFORM_LIBS% %EXTRA_LDFLAGS%
if errorlevel 1 goto cli_failed
echo built %OUT%
endlocal & exit /b 0
:cli_failed
echo error: build failed
endlocal & exit /b 1

:build_gui
setlocal
set "OUT=%~1"
if not defined OUT set "OUT=bin\statigen-studio.exe"
echo compiling %OUT% with %CXX% ...
"%CXX%" -std=c++20 -O2 -Wall -Wextra -mwindows -Isrc -D_WIN32_WINNT=0x0601 -DUNICODE -D_UNICODE -o "%OUT%" %GUI_SRC% %CORE_SRC% assets/statigen-studio.rc -static -static-libgcc -static-libstdc++ %PLATFORM_LIBS% %GUI_PLATFORM_LIBS% %EXTRA_LDFLAGS%
if errorlevel 1 goto gui_failed
echo built %OUT%
endlocal & exit /b 0
:gui_failed
echo error: build failed
endlocal & exit /b 1

:fail
popd
exit /b 1

rem README.md, CHANGES.md and LICENSE.md are the single sources; their
rem copies in bin\ are what ships with the executables.
:sync_docs
if exist "README.md" copy /Y "README.md" "bin\README.md" >nul
if exist "CHANGES.md" copy /Y "CHANGES.md" "bin\CHANGES.md" >nul
if exist "LICENSE.md" copy /Y "LICENSE.md" "bin\LICENSE.md" >nul
exit /b 0

:done
popd
exit /b 0
