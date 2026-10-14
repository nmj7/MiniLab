cmake_minimum_required(VERSION 3.20)
project(MiniLab VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(MINILAB_BUILD_TESTS "Build the GoogleTest suite" ON)

# ---- Core library: no UI or browser code, shared by the CLI and WASM ----
add_library(minilab_core
  core/src/Errors.cpp
  core/src/Matrix.cpp
  core/src/Lexer.cpp
  core/src/Ast.cpp
  core/src/Parser.cpp
  core/src/Formatter.cpp
  core/src/Builtins.cpp
  core/src/Evaluator.cpp
  core/src/Interpreter.cpp
)
target_include_directories(minilab_core PUBLIC core/include)
target_compile_options(minilab_core PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

# ---- Native CLI ----
add_executable(minilab cli/main.cpp)
target_link_libraries(minilab PRIVATE minilab_core)
target_compile_options(minilab PRIVATE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

# ---- Tests ----
if(MINILAB_BUILD_TESTS)
  include(FetchContent)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  add_executable(minilab_tests
    tests/test_matrix.cpp
    tests/test_lexer.cpp
    tests/test_parser.cpp
    tests/test_formatter.cpp
    tests/test_evaluator.cpp
    tests/test_builtins.cpp
    tests/test_errors.cpp
    tests/test_golden.cpp
  )
  target_link_libraries(minilab_tests PRIVATE minilab_core GTest::gtest_main)
  target_compile_definitions(minilab_tests PRIVATE
    MINILAB_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  target_compile_options(minilab_tests PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

  include(GoogleTest)
  gtest_discover_tests(minilab_tests)

  # The CLI must reproduce the spec's example session line for line.
  add_test(NAME cli_spec_session
    COMMAND ${CMAKE_COMMAND}
      -DCLI=$<TARGET_FILE:minilab>
      -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/tests/cli/spec_session.m
      -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/cli/spec_session.out
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli/run_cli_test.cmake)
endif()
