# Another project that uses Fuga as a library, as the accompanist will: it brings Fuga with
# FetchContent and links its libraries. The `consumer` test of Fuga builds and runs it, so
# that using Fuga from outside keeps working, without building fugac or Fuga's tests.
cmake_minimum_required(VERSION 3.20)
project(fuga_consumer LANGUAGES CXX)

include(FetchContent)
# A real project would give GIT_REPOSITORY and GIT_TAG; the test uses this copy of Fuga.
FetchContent_Declare(fuga SOURCE_DIR ${FUGA_SOURCE_DIR})
FetchContent_MakeAvailable(fuga)

# Only the libraries: nothing else of Fuga may be built here.
foreach(target fugac fuga_unittests)
  if(TARGET ${target})
    message(FATAL_ERROR "Fuga built ${target} inside another project")
  endif()
endforeach()

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE fuga::theory fuga::syntax fuga::sema fuga::backend)
