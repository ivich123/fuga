# GoogleTest is downloaded at configure time (only the first time).
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  FIND_PACKAGE_ARGS NAMES GTest
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)  # needed on Windows/MSVC only
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(fuga_unittests
  test_lexer.cpp
  test_diagnostics.cpp
  test_parser.cpp
  test_decode.cpp
  test_loader.cpp
  test_key.cpp
  test_theory.cpp
  test_chord.cpp
  test_harmony.cpp
  test_chords.cpp
  test_instruments.cpp
  test_sema.cpp
  test_directives.cpp
  test_midi.cpp
)
target_link_libraries(fuga_unittests PRIVATE fuga_backend GTest::gtest_main)
# The loader tests read the libraries of the golden tests.
target_compile_definitions(fuga_unittests PRIVATE FUGA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_compile_options(fuga_unittests PRIVATE ${FUGA_WARNINGS})

# Registers every TEST() as a separate ctest test.
include(GoogleTest)
gtest_discover_tests(fuga_unittests)