# Lua 5.1.5, built from third_party so the module stays self-contained.
if(NOT TARGET squabble_lua)
  add_subdirectory(${PROJECT_SOURCE_DIR}/third_party/lua-5.1.5 ${CMAKE_BINARY_DIR}/third_party/lua-5.1.5)
endif()

file(GLOB SQUABBLE_SCRIPT_HOSTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/hosts/*.cpp)
add_library(squabble_script STATIC
  CLuaManager.cpp
  CLuaThread.cpp
  CLuaObject.cpp
  SystemBindings.cpp
  EngineBindings.cpp
  FolderFileSystem.cpp
  ${SQUABBLE_SCRIPT_HOSTS})
target_include_directories(squabble_script PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_script PUBLIC squabble_platform squabble_lua)

if(SQUABBLE_BUILD_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  add_subdirectory(tests)
endif()
