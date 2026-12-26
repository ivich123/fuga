cmake_minimum_required(VERSION 3.20)
project(fuga VERSION 0.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Fuga is either the project being built, or a library inside another one, which brings it
# with FetchContent or add_subdirectory. fugac and the tests are only built in the first
# case; another project gets the libraries (fuga::theory, fuga::syntax, fuga::sema,
# fuga::backend) and nothing else, unless it asks.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(FUGA_TOP_LEVEL ON)
else()
  set(FUGA_TOP_LEVEL OFF)
endif()
option(FUGA_BUILD_TOOLS "Build fugac" ${FUGA_TOP_LEVEL})
option(FUGA_BUILD_TESTS "Build and register the tests (they need fugac)" ${FUGA_TOP_LEVEL})
if(FUGA_BUILD_TESTS AND NOT FUGA_BUILD_TOOLS)
  message(FATAL_ERROR "FUGA_BUILD_TESTS needs FUGA_BUILD_TOOLS: the tests run fugac")
endif()

# The build type is for whoever builds: Fuga only picks one when it is the project.
if(FUGA_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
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

if(FUGA_BUILD_TOOLS)
  add_subdirectory(tools/fugac)
endif()

if(NOT FUGA_BUILD_TESTS)
  return()
endif()

enable_testing()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME golden
           COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/run_golden.py
                   $<TARGET_FILE:fugac> ${PROJECT_SOURCE_DIR}/tests/golden)
endif()

# The command line itself: help, version and wrong arguments.
add_test(NAME cli.version COMMAND fugac --version)
set_tests_properties(cli.version PROPERTIES PASS_REGULAR_EXPRESSION "^fugac ${PROJECT_VERSION}")
add_test(NAME cli.help COMMAND fugac --help)
set_tests_properties(cli.help PROPERTIES PASS_REGULAR_EXPRESSION "usage: fugac")
add_test(NAME cli.two_files COMMAND fugac a.fuga b.fuga)
set_tests_properties(cli.two_files PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.missing_value COMMAND fugac a.fuga -o)
set_tests_properties(cli.missing_value PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.unknown_option COMMAND fugac --loud a.fuga)
set_tests_properties(cli.unknown_option PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.bad_tempo COMMAND fugac ${PROJECT_SOURCE_DIR}/tests/golden/basics/01_scale.fuga --tempo 0)
set_tests_properties(cli.bad_tempo PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.cannot_write COMMAND fugac ${PROJECT_SOURCE_DIR}/tests/golden/basics/01_scale.fuga
                                       -o ${PROJECT_BINARY_DIR}/no/such/dir/out.mid)
set_tests_properties(cli.cannot_write PROPERTIES WILL_FAIL TRUE)

# What the options print and write.
add_test(NAME cli.dump_tokens
         COMMAND fugac --dump-tokens ${PROJECT_SOURCE_DIR}/tests/golden/basics/01_scale.fuga)
set_tests_properties(cli.dump_tokens PROPERTIES PASS_REGULAR_EXPRESSION "4:1 +KwKey +'key'")
add_test(NAME cli.dump_ast COMMAND fugac --dump-ast ${PROJECT_SOURCE_DIR}/tests/golden/basics/01_scale.fuga)
set_tests_properties(cli.dump_ast PROPERTIES PASS_REGULAR_EXPRESSION
                                             "Voice soprano  <7:1>\n +Bar 1\n +Note C4 :4")
add_test(NAME cli.analyze
         COMMAND fugac --analyze ${PROJECT_SOURCE_DIR}/examples/rain_on_glass/song.fuga)
set_tests_properties(cli.analyze PROPERTIES PASS_REGULAR_EXPRESSION
                                            "key A minor\nbar +1 +Am +i\nbar +2 +F +VI\n")
add_test(NAME cli.analyze_no_chords
         COMMAND fugac --analyze ${PROJECT_SOURCE_DIR}/tests/golden/basics/01_scale.fuga)
set_tests_properties(cli.analyze_no_chords PROPERTIES PASS_REGULAR_EXPRESSION "no chords to analyze")
add_test(NAME cli.compile
         COMMAND ${CMAKE_COMMAND} -DFUGAC=$<TARGET_FILE:fugac>
                 -DINPUT=${PROJECT_SOURCE_DIR}/tests/golden/basics/01_scale.fuga
                 -DOUTPUT=${PROJECT_BINARY_DIR}/cli_compile.mid
                 -P ${PROJECT_SOURCE_DIR}/tests/cli/compile_midi.cmake)

# Another project that brings Fuga with FetchContent, built and run from scratch.
add_test(NAME consumer
         COMMAND ${CMAKE_CTEST_COMMAND} --build-and-test
                 ${PROJECT_SOURCE_DIR}/tests/consumer ${PROJECT_BINARY_DIR}/consumer
                 --build-generator ${CMAKE_GENERATOR}
                 --build-options -DFUGA_SOURCE_DIR=${PROJECT_SOURCE_DIR}
                                 -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
                 --test-command consumer)
set_tests_properties(consumer PROPERTIES PASS_REGULAR_EXPRESSION "fuga works as a library"
                                         TIMEOUT 600)

option(FUGA_BUILD_UNITTESTS "Build the unit tests (downloads GoogleTest)" ON)
if(FUGA_BUILD_UNITTESTS)
  add_subdirectory(tests/unit)
endif()