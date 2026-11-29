# MiniPy to C++ translator - CMake build (alternative to build.bat).
#
#   cmake -S . -B build-cmake -G "MinGW Makefiles"
#   cmake --build build-cmake
#   ctest --test-dir build-cmake --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(MiniPyToCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# GUI-independent compiler core (lexer, parser, semantic analysis, code generation).
add_library(minipy_core STATIC
  src/core/Token.cpp
  src/core/Diagnostics.cpp
  src/core/Automaton.cpp
  src/core/Lexer.cpp
  src/core/Grammar.cpp
  src/core/Parser.cpp
  src/core/Semantic.cpp
  src/core/CodeGen.cpp
  src/core/Compiler.cpp)
target_include_directories(minipy_core PUBLIC src/core)

if(MSVC)
  target_compile_options(minipy_core PRIVATE /W4 /utf-8)
else()
  target_compile_options(minipy_core PRIVATE -Wall -Wextra)
endif()

# Link the C++ runtime statically with MinGW so the .exe files run outside MSYS/MinGW shells.
if(MINGW)
  set(MINIPY_STATIC_LINK -static)
endif()

add_executable(minipyc src/cli/minipyc.cpp)
target_link_libraries(minipyc PRIVATE minipy_core)
target_link_options(minipyc PRIVATE ${MINIPY_STATIC_LINK})

if(WIN32)
  enable_language(RC)
  add_executable(minipy_gui WIN32 src/gui/main_gui.cpp src/gui/minipy_gui.rc)
  target_link_libraries(minipy_gui PRIVATE minipy_core comctl32 comdlg32 gdi32 gdiplus shell32)
  target_compile_definitions(minipy_gui PRIVATE UNICODE _UNICODE)
  if(MINGW)
    target_link_options(minipy_gui PRIVATE -municode ${MINIPY_STATIC_LINK})
  endif()
  if(MSVC)
    target_compile_options(minipy_gui PRIVATE /utf-8)
  endif()
endif()

# Tests. End-to-end tests compile the generated C++ with a GCC-compatible compiler
# (g++ or clang++). With MSVC, set MINIPY_TEST_CXX to a g++/clang++ path or the
# end-to-end runs are reported as skipped.
if(MSVC)
  set(_default_test_cxx "")
else()
  set(_default_test_cxx "${CMAKE_CXX_COMPILER}")
endif()
set(MINIPY_TEST_CXX "${_default_test_cxx}" CACHE STRING "Compiler used by end-to-end tests")

add_executable(minipy_tests tests/test_main.cpp)
target_link_libraries(minipy_tests PRIVATE minipy_core)
target_compile_definitions(minipy_tests PRIVATE MINIPY_TEST_CXX="${MINIPY_TEST_CXX}")
if(MSVC)
  target_compile_options(minipy_tests PRIVATE /utf-8)
endif()

enable_testing()
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/e2e)
add_test(NAME minipy_tests COMMAND minipy_tests ${CMAKE_BINARY_DIR}/e2e)
