cmake_minimum_required(VERSION 3.24)
project(squabble VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SQUABBLE_BUILD_GAME "Build the game executable" ON)
option(SQUABBLE_BUILD_IMPORTER "Build the asset importer (desktop and web)" ON)
option(SQUABBLE_BUILD_LAUNCHER "Build the launcher (Windows only)" ON)
option(SQUABBLE_BUILD_TESTS "Build unit tests" ON)

# The Windows programs run without Microsoft's Visual C++ runtime installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(EMSCRIPTEN)
  # For everything, SDL too: exceptions need the same model everywhere. The importer throws them.
  add_compile_options(-fwasm-exceptions)
  add_link_options(-fwasm-exceptions)
endif()

include(cmake/Dependencies.cmake)
include(cmake/WindowsManifest.cmake)

# Before any add_subdirectory so tests registered below src/ and tools/ count.
if(SQUABBLE_BUILD_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  enable_testing()
endif()

add_subdirectory(src)
if(SQUABBLE_BUILD_IMPORTER AND NOT ANDROID AND NOT IOS)
  add_subdirectory(tools/importer)
  if(WIN32 AND SQUABBLE_BUILD_LAUNCHER)
    add_subdirectory(tools/launcher)
  endif()
endif()
if(SQUABBLE_BUILD_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  add_subdirectory(tests)
endif()
if(EMSCRIPTEN)
  add_subdirectory(web)
endif()
