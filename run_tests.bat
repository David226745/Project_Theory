@echo off
rem ---------------------------------------------------------------------------
rem run_tests.bat - runs the automated tests (build first with build.bat).
rem The output is also saved to build\test_results.txt.
rem ---------------------------------------------------------------------------
setlocal
cd /d "%~dp0"
if not exist build\minipy_tests.exe (
  echo build\minipy_tests.exe not found. Run build.bat first.
  exit /b 1
)
if not exist build\e2e mkdir build\e2e
build\minipy_tests.exe "%~dp0build\e2e" > build\test_results.txt 2>&1
set RESULT=%ERRORLEVEL%
type build\test_results.txt
exit /b %RESULT%
