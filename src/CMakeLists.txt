# Each module is its own static library in its own directory, so parallel work
# touches separate CMakeLists. Add sources to your module's CMakeLists only.
set(SQUABBLE_MODULES platform engine render audio script game ui)
foreach(m IN LISTS SQUABBLE_MODULES)
  add_subdirectory(${m})
endforeach()

# Umbrella target squabble_runtime that links every module (tests, tools and the game use it).
add_library(squabble_runtime INTERFACE)
foreach(m IN LISTS SQUABBLE_MODULES)
  target_link_libraries(squabble_runtime INTERFACE squabble_${m})
endforeach()

if(SQUABBLE_BUILD_GAME)
  add_executable(squabble app/Main.cpp)
  target_link_libraries(squabble PRIVATE squabble_runtime)
  if(EMSCRIPTEN)
    set_target_properties(squabble PROPERTIES SUFFIX ".html")
  endif()
endif()
