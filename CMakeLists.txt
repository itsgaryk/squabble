cmake_minimum_required(VERSION 3.24)
project(squabble VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SQUABBLE_BUILD_GAME "Build the game executable" ON)
option(SQUABBLE_BUILD_IMPORTER "Build the asset importer (desktop only)" ON)
option(SQUABBLE_BUILD_TESTS "Build unit tests" ON)

include(cmake/Dependencies.cmake)

# Before any add_subdirectory so tests registered below src/ and tools/ count.
if(SQUABBLE_BUILD_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  enable_testing()
endif()

add_subdirectory(src)
if(SQUABBLE_BUILD_IMPORTER AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  add_subdirectory(tools/importer)
endif()
if(SQUABBLE_BUILD_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  add_subdirectory(tests)
endif()
