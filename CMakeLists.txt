cmake_minimum_required(VERSION 3.14)
project(bminor_ide VERSION 1.0.0 LANGUAGES CXX)

# ---------------------------------------------------------------------------
# B-Minor IDE front-end (phase 1: lexer, parser, AST, syntax highlighter)
# Only the C++17 standard library is used; no external dependencies.
# ---------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
  add_compile_options(/W4 /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Wshadow)
endif()

# Core library: everything except the command-line driver, so that the
# unit tests can link against exactly the same code the tool uses.
add_library(bminor_core STATIC
  src/common/source.cpp
  src/common/diagnostics.cpp
  src/lexer/token.cpp
  src/lexer/lexer.cpp
  src/ast/ast.cpp
  src/ast/ast_printer.cpp
  src/parser/parser.cpp
  src/semantic/resolver.cpp
  src/semantic/type_checker.cpp
  src/intellisense/completion.cpp
  src/intellisense/hover.cpp
  src/highlight/highlighter.cpp
  src/highlight/ansi_renderer.cpp
  src/highlight/html_renderer.cpp
)
target_include_directories(bminor_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Command-line tool
add_executable(bminor src/main.cpp)
target_link_libraries(bminor PRIVATE bminor_core)

# ---------------------------------------------------------------------------
# Tests:  cmake --build build && ctest --test-dir build --output-on-failure
# ---------------------------------------------------------------------------
option(BMINOR_BUILD_TESTS "Build the unit and golden tests" ON)
if(BMINOR_BUILD_TESTS)
  enable_testing()
  add_executable(bminor_tests
    tests/test_main.cpp
    tests/test_lexer.cpp
    tests/test_parser.cpp
    tests/test_highlighter.cpp
    tests/test_robustness.cpp
    tests/test_symbol_table.cpp
    tests/test_resolver.cpp
    tests/test_type_checker.cpp
    tests/test_completion.cpp
    tests/test_hover.cpp
    tests/test_diagnostics.cpp
  )
  target_link_libraries(bminor_tests PRIVATE bminor_core)
  add_test(NAME unit_tests COMMAND bminor_tests)

  # Golden tests: tests/golden/NAME.bminor plus expected NAME.tokens / .ast / .diag / .highlight.
  # Regenerate after an intended output change (and review the diff!):
  #   cmake -DBMINOR=build/bminor -DDIR=tests/golden -DCASE=NAME -DUPDATE=1 -P tests/golden.cmake
  file(GLOB golden_cases CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/*.bminor)
  foreach(case_file IN LISTS golden_cases)
    get_filename_component(case_name ${case_file} NAME_WE)
    add_test(NAME golden_${case_name}
             COMMAND ${CMAKE_COMMAND} -DBMINOR=$<TARGET_FILE:bminor>
                     -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/golden -DCASE=${case_name}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden.cmake)
  endforeach()
endif()
