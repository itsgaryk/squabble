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
  EngineLuaManager.cpp
  ${SQUABBLE_SCRIPT_HOSTS})
target_include_directories(squabble_script PUBLIC ${PROJECT_SOURCE_DIR}/src)
# The host implementations (hosts/GameHosts.cpp) sit on the game rules.
target_link_libraries(squabble_script PUBLIC squabble_engine squabble_game squabble_lua)

