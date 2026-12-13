@echo off
setlocal EnableExtensions DisableDelayedExpansion

if not "%~2"=="" goto :usage
if not "%~1"=="" if /i not "%~1"=="--test" goto :usage
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo Run from an x64 Native Tools Command Prompt for Visual Studio. 1>&2
    exit /b 2
)
if /i "%~1"=="--test" (
    if not exist "%MHW_TEXT_BIN%" (
        echo Set MHW_TEXT_BIN to the path of your local 15.23 .text dump. 1>&2
        exit /b 2
    )
    for %%F in ("%MHW_TEXT_BIN%") do set "MHW_TEXT_BIN=%%~fF"
)

if not exist "%~dp0build\standalone\" (
    mkdir "%~dp0build\standalone" || exit /b 1
)
pushd "%~dp0build\standalone" || exit /b 1

set "CXX_FLAGS=/nologo /std:c++17 /utf-8 /EHsc /GR- /O2 /GL /MT /I..\..\include"
set "DEFINES=/DWIN32 /DNDEBUG /D_WINDOWS /DNOMINMAX"
set "LD_FLAGS=/MACHINE:X64 /LTCG /INCREMENTAL:NO /OPT:REF /OPT:ICF kernel32.lib"

cl.exe %CXX_FLAGS% %DEFINES% /LD /Fe:rng_weapon_meld.dll ^
    ..\..\src\plugin\plugin.cpp ^
    ..\..\src\rng\draw_callbacks.cpp ^
    ..\..\src\cli\catalog_command.cpp ^
    ..\..\src\cli\cli_parser.cpp ^
    ..\..\src\cli\commands.cpp ^
    ..\..\src\cli\console_view.cpp ^
    ..\..\src\game\native1523.cpp ^
    ..\..\src\game\weapon_names.cpp ^
    /link %LD_FLAGS%
if errorlevel 1 goto :failed
if /i not "%~1"=="--test" goto :done

cl.exe %CXX_FLAGS% %DEFINES% /Fe:test_weapon_meld.exe ^
    ..\..\tests\test.cpp ^
    ..\..\tests\test_selection.cpp ^
    ..\..\tests\mock_host.cpp ^
    ..\..\tests\dll_scenarios.cpp ^
    ..\..\src\game\native1523.cpp ^
    ..\..\src\game\weapon_names.cpp ^
    /link /SUBSYSTEM:CONSOLE %LD_FLAGS%
if errorlevel 1 goto :failed
set "WMELD_TEST_DLL=%CD%\rng_weapon_meld.dll"
.\test_weapon_meld.exe
if errorlevel 1 goto :failed

:done
popd
exit /b 0

:failed
popd
exit /b 1

:usage
echo Usage: build_standalone.bat [--test] 1>&2
exit /b 2
