@echo off
rem ---------------------------------------------------------------------------
rem build.bat - builds the MiniPy to C++ translator with MinGW-w64 g++.
rem Produces build\minipy_gui.exe, build\minipyc.exe and build\minipy_tests.exe.
rem Usage:  build.bat          (from any folder; paths are relative to this file)
rem ---------------------------------------------------------------------------
setlocal
cd /d "%~dp0"

where g++ >nul 2>nul
if errorlevel 1 (
  echo ERROR: g++ was not found on PATH. Install MinGW-w64 ^(for example WinLibs^) and retry.
  exit /b 1
)
where windres >nul 2>nul
if errorlevel 1 (
  echo ERROR: windres was not found on PATH ^(it ships with MinGW-w64^).
  exit /b 1
)

rem Full path of g++ with forward slashes; the tests use it to compile generated C++.
for /f "delims=" %%i in ('where g++') do (
  set "CXX=%%i"
  goto :have_cxx
)
:have_cxx
set "CXXF=%CXX:\=/%"

if not exist build mkdir build
if not exist build\e2e mkdir build\e2e

set CORE=src\core\Token.cpp src\core\Diagnostics.cpp src\core\Automaton.cpp src\core\Lexer.cpp src\core\Grammar.cpp src\core\Parser.cpp src\core\Semantic.cpp src\core\CodeGen.cpp src\core\Compiler.cpp
set FLAGS=-std=c++17 -O2 -Wall -Wextra

echo [1/4] Compiling GUI resources
windres src\gui\minipy_gui.rc -O coff -o build\minipy_gui_res.o || goto :fail

echo [2/4] Building build\minipy_gui.exe
g++ %FLAGS% -municode -mwindows -static %CORE% src\gui\main_gui.cpp build\minipy_gui_res.o -o build\minipy_gui.exe -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 || goto :fail

echo [3/4] Building build\minipyc.exe
g++ %FLAGS% -static %CORE% src\cli\minipyc.cpp -o build\minipyc.exe || goto :fail

echo [4/4] Building build\minipy_tests.exe
g++ %FLAGS% -DMINIPY_TEST_CXX="\"%CXXF%\"" %CORE% tests\test_main.cpp -o build\minipy_tests.exe || goto :fail

echo.
echo Build succeeded.
echo   GUI:   build\minipy_gui.exe
echo   CLI:   build\minipyc.exe examples\demo.minipy
echo   Tests: run_tests.bat
exit /b 0

:fail
echo.
echo BUILD FAILED.
exit /b 1
