cmake_minimum_required(VERSION 3.16)
project(arkdown_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(arkdown_core
  src/core.cpp
  src/markdown_render.cpp
)
target_include_directories(arkdown_core PUBLIC include)

# Warnings-as-signal, not warnings-as-noise: this library crosses an FFI
# boundary, so silently-wrong implicit conversions are worth catching here
# rather than as a segfault three layers up in Rust or JS.
if(MSVC)
  target_compile_options(arkdown_core PRIVATE /W4)
else()
  target_compile_options(arkdown_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(ARKDOWN_CORE_BUILD_TESTS "Build arkdown_core unit tests" ON)
if(ARKDOWN_CORE_BUILD_TESTS)
  enable_testing()
  add_executable(arkdown_core_tests tests/render_tests.cpp src/markdown_render.cpp)
  target_include_directories(arkdown_core_tests PRIVATE src include)
  add_test(NAME arkdown_core_tests COMMAND arkdown_core_tests)
endif()
