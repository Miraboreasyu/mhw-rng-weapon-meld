@echo off
setlocal
if not "%~2"=="" exit /b 2
if not "%~1"=="" if /i not "%~1"=="--test" exit /b 2
pushd "%~dp0"
call sync_sdk.bat
if errorlevel 1 goto :fail
if /i "%~1"=="--test" goto :test
call ..\..\tools\build.bat --mod mhw_rng_weapon_meld
if errorlevel 1 goto :fail
goto :ok
:test
call ..\..\tools\build.bat --mod mhw_rng_weapon_meld --with-tests --run-tests
if errorlevel 1 goto :fail
set "PY=%MHWQ_PYTHON%"
if not defined PY set "PY=python"
"%PY%" -B tests\native_seed_flow.py
if errorlevel 1 goto :fail
:ok
popd
exit /b 0
:fail
popd
exit /b 1
