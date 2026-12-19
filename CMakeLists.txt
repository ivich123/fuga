cmake_minimum_required(VERSION 3.20)
project(fuga VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
  set(FUGA_WARNINGS /W4 /permissive-)
else()
  set(FUGA_WARNINGS -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

# Libraries, added as they appear (one target per folder, like LLVM):
#   lib/theory   -> fuga_theory   (no dependencies; reusable by the jam companion)
#   lib/syntax   -> fuga_syntax   (lexer, parser, AST)
#   lib/sema     -> fuga_sema     (timeline, checks, diagnostics)
#   lib/backend  -> fuga_backend  (MIDI)
add_subdirectory(lib)

add_subdirectory(tools/fugac)

enable_testing()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME golden
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/run_golden.py
                   $<TARGET_FILE:fugac> ${CMAKE_SOURCE_DIR}/tests/golden)
endif()

option(FUGA_BUILD_UNITTESTS "Build the unit tests (downloads GoogleTest)" ON)
if(FUGA_BUILD_UNITTESTS)
  add_subdirectory(tests/unit)
endif()