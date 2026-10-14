cmake_minimum_required(VERSION 3.20)
project(MiniLab VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The same sources build two ways:
#   native:  cmake -S . -B build && cmake --build build      -> minilab CLI + tests
#   browser: emcmake cmake -S . -B build-wasm && cmake --build build-wasm
#            -> web/src/engine/minilab.js + minilab.wasm
if(EMSCRIPTEN)
  set(MINILAB_DEFAULT_TESTS OFF)
  # Emscripten disables C++ exceptions by default; the interpreter relies on them.
  add_compile_options(-fexceptions)
  add_link_options(-fexceptions)
else()
  set(MINILAB_DEFAULT_TESTS ON)
endif()
option(MINILAB_BUILD_TESTS "Build the GoogleTest suite" ${MINILAB_DEFAULT_TESTS})

set(MINILAB_WARNINGS $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

include(FetchContent)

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
target_compile_options(minilab_core PRIVATE ${MINILAB_WARNINGS})

# ---- JSON session API used by the browser bridge (plain C++, testable natively) ----
FetchContent_Declare(
  json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(json)

add_library(minilab_session wasm/MiniLabSession.cpp)
target_include_directories(minilab_session PUBLIC wasm)
target_link_libraries(minilab_session PUBLIC minilab_core PRIVATE nlohmann_json::nlohmann_json)
target_compile_options(minilab_session PRIVATE ${MINILAB_WARNINGS})

if(EMSCRIPTEN)
  # ---- WebAssembly module for the web app ----
  add_executable(minilab_wasm wasm/bindings.cpp)
  target_link_libraries(minilab_wasm PRIVATE minilab_session)
  target_compile_options(minilab_wasm PRIVATE ${MINILAB_WARNINGS})
  target_link_options(minilab_wasm PRIVATE
    -lembind
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createMiniLab
    -sALLOW_MEMORY_GROWTH=1)
  set_target_properties(minilab_wasm PROPERTIES
    OUTPUT_NAME minilab
    SUFFIX ".js"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/web/src/engine)
else()
  # ---- Native CLI ----
  add_executable(minilab cli/main.cpp)
  target_link_libraries(minilab PRIVATE minilab_core)
  target_compile_options(minilab PRIVATE ${MINILAB_WARNINGS})

  # ---- Benchmark: naive vs cache-friendly multiplication ----
  add_executable(minilab_bench cli/bench.cpp)
  target_link_libraries(minilab_bench PRIVATE minilab_core)
  target_compile_options(minilab_bench PRIVATE ${MINILAB_WARNINGS})
endif()

# ---- Tests ----
if(MINILAB_BUILD_TESTS)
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
    tests/test_session.cpp
  )
  target_link_libraries(minilab_tests PRIVATE
    minilab_session nlohmann_json::nlohmann_json GTest::gtest_main)
  target_compile_definitions(minilab_tests PRIVATE
    MINILAB_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  target_compile_options(minilab_tests PRIVATE ${MINILAB_WARNINGS})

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
