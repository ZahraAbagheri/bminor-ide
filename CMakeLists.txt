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
  src/highlight/highlighter.cpp
  src/highlight/ansi_renderer.cpp
  src/highlight/html_renderer.cpp
)
target_include_directories(bminor_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Command-line tool
add_executable(bminor src/main.cpp)
target_link_libraries(bminor PRIVATE bminor_core)
